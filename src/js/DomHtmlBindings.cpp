// HTMLElement and the element interfaces that are not form controls: links,
// images, scripts, tables, templates, slots, media, canvas, dialog; and the
// SVG element interfaces.

#include "litebird/common/Base64.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/render/Canvas2D.hpp"
#include "litebird/render/SvgRenderer.hpp"
#include "litebird/render/ImageDecoder.hpp"
#include "litebird/render/MediaAudioCodecs.hpp"
#include "litebird/render/Mp4Container.hpp"
#include "litebird/render/OggContainer.hpp"
#include "litebird/render/WebmContainer.hpp"
#include "litebird/render/Mp3Container.hpp"
#include "litebird/render/MpegTsContainer.hpp"
#include "litebird/render/MpegPsContainer.hpp"
#include "litebird/net/DataUrl.hpp"
#include "litebird/render/SvgRenderer.hpp"
#include "litebird/render/WebGL.hpp"
#include "litebird/js/ImageBitmap.hpp"
#include "litebird/js/TypedArray.hpp"

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <iomanip>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace litebird {
namespace dom {

void register_media_interfaces();

namespace {

bool is_html_node(const Node& node) {
    return node.is_element() && !static_cast<const Element&>(node).is_foreign();
}
bool is_svg_node(const Node& node) {
    return node.is_element() && static_cast<const Element&>(node).element_namespace() == ElementNamespace::SVG;
}

LITEBIRD_DOM_TAG(is_table, "table")
LITEBIRD_DOM_TAG(is_row, "tr")
LITEBIRD_DOM_TAG(is_template, "template")
LITEBIRD_DOM_TAG(is_slot, "slot")
LITEBIRD_DOM_TAG(is_canvas, "canvas")
LITEBIRD_DOM_TAG(is_dialog, "dialog")
LITEBIRD_DOM_TAG(is_image, "img")
LITEBIRD_DOM_TAG(is_script, "script")

bool is_table_section(const Node& node) {
    return is_html_element(node, "tbody") || is_html_element(node, "thead") || is_html_element(node, "tfoot");
}
bool is_table_cell(const Node& node) {
    return is_html_element(node, "td") || is_html_element(node, "th");
}
bool is_hyperlink(const Node& node) {
    return is_html_element(node, "a") || is_html_element(node, "area");
}
bool is_media(const Node& node) {
    return is_html_element(node, "audio") || is_html_element(node, "video");
}

// --- HTMLMediaElement state (WHATWG HTML §4.8.11) ---------------------------
//
// A media element keeps a playback state that outlives its content
// attributes: the volume, whether it is muted right now (the `muted` content
// attribute is only the *default*, which `defaultMuted` reflects), where it
// is, and how fast it plays. It lives beside the wrapper the realm caches
// for the element, under hidden names, so nothing enumerates it.
double media_slot_number(const JsValue& wrapper, const char* name, double fallback) {
    if (const JsValue* stored = slot(wrapper, name)) return to_double(*stored);
    return fallback;
}
void media_slot_set_number(const JsValue& wrapper, const char* name, double value) {
    set_slot(wrapper, name, JsValue::make_number(value));
}
bool media_slot_bool(const JsValue& wrapper, const char* name, bool fallback) {
    if (const JsValue* stored = slot(wrapper, name)) return to_double(*stored) != 0.0;
    return fallback;
}
void media_slot_set_bool(const JsValue& wrapper, const char* name, bool value) {
    set_slot(wrapper, name, JsValue::make_number(value ? 1.0 : 0.0));
}
/// The state's number, refused when it is not finite (a WebIDL `double`
/// never is): the message a browser gives for `el.currentTime = NaN`.
double media_finite_double(Realm&, const JsValue& value, const char* what) {
    const double asked = to_double(value);
    if (!std::isfinite(asked)) {
        js_throw_type_error(std::string("Failed to set the '") + what +
                            "' property on 'HTMLMediaElement': The provided double value is non-finite.");
    }
    return asked;
}

// --- TimeRanges (WHATWG HTML, "TimeRanges") ---------------------------------
struct TimeRangesState : JsExotic {
    std::vector<std::pair<double, double>> ranges;
};

void setup_time_ranges(Iface& I) {
    I.getter("length", [](Realm&) {
        if (auto* st = state_of<TimeRangesState>(JsValue::current_this())) {
            return num(static_cast<double>(st->ranges.size()));
        }
        return num(0);
    });
    auto at = [](Realm& r, Args args, const char* name, bool is_end) -> JsValue {
        require_args(args, 1, name);
        const uint32_t index = to_ulong(js_arg(args, 0));
        auto* st = state_of<TimeRangesState>(JsValue::current_this());
        if (!st || index >= st->ranges.size()) {
            throw_dom(r, "IndexSizeError",
                      std::string(name) + ": index " + std::to_string(index) + " is out of range.");
            return undefined();
        }
        return num(is_end ? st->ranges[index].second : st->ranges[index].first);
    };
    I.method("start", 1, [at](Realm& r, Args args) -> JsValue { return at(r, args, "TimeRanges.start", false); });
    I.method("end", 1, [at](Realm& r, Args args) -> JsValue { return at(r, args, "TimeRanges.end", true); });
}

JsValue make_time_ranges(Realm& realm, std::vector<std::pair<double, double>> ranges = {}) {
    auto st = std::make_shared<TimeRangesState>();
    st->ranges = std::move(ranges);
    return realm.make("TimeRanges", st);
}

// --- MediaError (WHATWG HTML §4.8.11.3) -------------------------------------
struct MediaErrorState : JsExotic {
    int code{0};
    std::string message;
};

void setup_media_error(Iface& I) {
    I.constant("MEDIA_ERR_ABORTED", 1);
    I.constant("MEDIA_ERR_NETWORK", 2);
    I.constant("MEDIA_ERR_DECODE", 3);
    I.constant("MEDIA_ERR_SRC_NOT_SUPPORTED", 4);
    I.getter("code", [](Realm&) {
        auto* st = state_of<MediaErrorState>(JsValue::current_this());
        return num(st ? st->code : 0);
    });
    I.getter("message", [](Realm&) {
        auto* st = state_of<MediaErrorState>(JsValue::current_this());
        return str(st ? st->message : "");
    });
}

JsValue make_media_error(Realm& r, int code, const std::string& msg) {
    auto st = std::make_shared<MediaErrorState>();
    st->code = code;
    st->message = msg;
    return r.make("MediaError", st);
}

std::string media_slot_string(const JsValue& wrapper, const char* name) {
    if (const JsValue* stored = slot(wrapper, name)) return to_str(*stored);
    return {};
}
void media_slot_set_string(const JsValue& wrapper, const char* name, const std::string& value) {
    set_slot(wrapper, name, str(value));
}

// --- loading data: media with the row's demuxers ------------------------------
//
// The element's load path used to know exactly one kind of bytes — WAV — and
// answered every other data URL as unsupported. The row's container demuxers
// landed since (#1464 MP4/Ogg, #1505 WebM, #1537 MP3, #1566 MPEG-TS, #1591
// MPEG-PS), so the load path now sniffs every container those parsers read
// and answers what the engine can honestly answer for the bytes:
//
//   * files whose audio decodes — WAV PCM, an MP4's PCM (`ipcm`/`fpcm`/`twos`
//     family) tracks, an MPEG audio stream's layers I and II and MPEG-1
//     layer III (the decoder #1728 landed) — load metadata:
//     HAVE_ENOUGH_DATA, a finite duration, `buffered` and `currentSrc` set.
//   * files whose codecs stay refused — vorbis, opus, flac, Layer III, AAC,
//     H.264 and the rest — answer the resource-selection failure the HTML
//     specification answers for codecs the user agent cannot decode:
//     MEDIA_ERR_SRC_NOT_SUPPORTED carrying the codec's recorded refusal
//     reason, HAVE_NOTHING, NaN duration — so `play()` rejects instead of
//     resolving into silence.
//
// Duration arithmetic per container: an MP4's track duration over its own
// timescale (`mdhd`), an MPEG audio stream's frames-times-samples-per-frame
// over the rate (the demuxer's `duration_ns`), a TS or PS audio track's PES
// PTS span over the 90 kHz clock. The element never decodes anything here:
// decodability is the codec's identity, the same identity
// `decode_mpeg_audio_layers_1_2` and `decode_pcm_track` answer to.
struct MediaLoadAnswer {
    bool ok = false;              // true: metadata loads
    double duration_seconds = 0;  // finite when ok
    std::string refusal;          // why not, when not ok
};

std::string media_webm_codec_display(const std::string& codec_id) {
    // "A_OPUS" reads "opus audio", "V_VP9" reads "VP9 video" — the display
    // the refusal reasons use, per Matroska's codec registry.
    if (codec_id == "A_OPUS") return "opus audio";
    if (codec_id == "A_VORBIS") return "vorbis audio";
    if (codec_id == "V_VP8") return "VP8 video";
    if (codec_id == "V_VP9") return "VP9 video";
    if (codec_id == "V_AV1") return "AV1 video";
    return codec_id;
}

/// One track's answer: true when this wiring loads the track's codec.
bool media_track_loadable_mp4(const Mp4Container::Track& t) {
    return t.is_audio && t.is_pcm();
}

MediaLoadAnswer media_load_data_media(const uint8_t* data, std::size_t size) {
    MediaLoadAnswer ans;
    auto refuse = [&ans](const std::string& reason) {
        ans.ok = false;
        ans.refusal = reason;
    };

    // WAV: the landed decode answers both the sniff and the duration.
    if (size >= 12 && std::memcmp(data, "RIFF", 4) == 0 && std::memcmp(data + 8, "WAVE", 4) == 0) {
        WavAudio wav;
        std::string err;
        if (!decode_wav(data, size, wav, err)) {
            refuse(err);
            return ans;
        }
        ans.ok = true;
        ans.duration_seconds = wav.duration_seconds;
        return ans;
    }

    // Ogg: every codec Ogg carries is compressed, so any Ogg the parser
    // accepts is refused by the codec the first stream's bos names.
    if (size >= 4 && std::memcmp(data, "OggS", 4) == 0) {
        OggContainer::File ogg = OggContainer::parse(data, size);
        if (ogg.status != OggContainer::Status::Ok) {
            refuse("Ogg container error: " + ogg.error);
            return ans;
        }
        if (ogg.streams.empty()) {
            refuse("Ogg file carries no logical bitstream");
            return ans;
        }
        const std::string& codec = ogg.streams.front().codec;
        refuse(codec.empty() ? "an unrecognized Ogg codec is not decoded"
                             : codec + " audio is not decoded");
        return ans;
    }

    // WebM: the EBML document's tracks name their codecs; every one is
    // refused here, video and audio alike.
    if (WebmContainer::looks_like_webm(data, size)) {
        WebmContainer::File webm = WebmContainer::parse(data, size);
        if (webm.status != WebmContainer::Status::Ok) {
            refuse("WebM container error: " + webm.error);
            return ans;
        }
        for (const auto& t : webm.tracks) {
            if (t.is_video || t.is_audio) {
                refuse(media_webm_codec_display(t.codec_id) + " is not decoded");
                return ans;
            }
        }
        refuse("a WebM document with no playable track");
        return ans;
    }

    // MP4: a `ftyp` box opens it. A video track, or an audio track this
    // wiring does not decode (everything but PCM), refuses with the codec
    // the `stsd` entry names; a fragmented movie refuses with the parser's
    // own reason.
    if (size >= 12 && std::memcmp(data + 4, "ftyp", 4) == 0) {
        Mp4Container::File mp4 = Mp4Container::parse(data, size);
        if (mp4.status != Mp4Container::Status::Ok) {
            refuse("MP4 container error: " + mp4.error);
            return ans;
        }
        double duration = 0.0;
        bool any_audio = false;
        for (const auto& t : mp4.tracks) {
            if (t.is_video) {
                refuse(t.codec_fourcc + " video is not decoded");
                return ans;
            }
            if (t.is_audio) {
                any_audio = true;
                if (!media_track_loadable_mp4(t)) {
                    refuse("MP4 audio codec '" + t.codec_fourcc +
                           "' is not decoded (only PCM tracks load)");
                    return ans;
                }
                if (t.timescale > 0) {
                    duration = std::max(duration, static_cast<double>(t.duration_in_timescale) /
                                                       static_cast<double>(t.timescale));
                }
            }
        }
        if (!any_audio) {
            refuse("an MP4 with no audio track");
            return ans;
        }
        ans.ok = true;
        ans.duration_seconds = duration;
        return ans;
    }

    // MPEG audio: an ID3 tag or a frame sync opens it. Layer III refuses
    // with its recorded reason; layers I and II load with the demuxer's
    // frames-times-samples duration.
    if (size >= 3 && std::memcmp(data, "ID3", 3) == 0) {
        Mp3Container::File mp3 = Mp3Container::parse(data, size);
        if (mp3.status != Mp3Container::Status::Ok) {
            refuse("MP3 container error: " + mp3.error);
            return ans;
        }
        // #1728 landed MPEG-1 Layer III's decoder; the low-sampling-
        // frequency extension's Layer III stays its own piece, and the
        // refusal is the recorded one.
        if (mp3.layer == 3 && mp3.version_name != "MPEG1") {
            refuse("MPEG audio layer III in the low-sampling-frequency "
                   "extension (MPEG-2/2.5) is not decoded");
            return ans;
        }
        ans.ok = true;
        ans.duration_seconds = static_cast<double>(mp3.duration_ns) / 1e9;
        return ans;
    }
    if (size >= 2 && data[0] == 0xFF && (data[1] & 0xE0) == 0xE0) {
        Mp3Container::File mp3 = Mp3Container::parse(data, size);
        if (mp3.status == Mp3Container::Status::Ok) {
            if (mp3.layer == 3 && mp3.version_name != "MPEG1") {
                refuse("MPEG audio layer III in the low-sampling-frequency "
                       "extension (MPEG-2/2.5) is not decoded");
                return ans;
            }
            ans.ok = true;
            ans.duration_seconds = static_cast<double>(mp3.duration_ns) / 1e9;
            return ans;
        }
        if (mp3.status == Mp3Container::Status::Malformed) {
            refuse("MP3 container error: " + mp3.error);
            return ans;
        }
        // A 0xFF 0xEx head is no MPEG audio frame after all: fall through
        // to the unrecognized answer below.
    }

    // MPEG audio layers in a TS or PS track: the layer the payload names
    // decides, the way `decode_mpeg_audio_layers_1_2` would.
    auto ts_ps_audio_decodable = [](const uint8_t* payload, std::size_t payload_size,
                                    std::string& why_not) {
        Mp3Container::File mp3 = Mp3Container::parse(payload, payload_size);
        if (mp3.status == Mp3Container::Status::Ok
            && ((mp3.layer >= 1 && mp3.layer <= 2)
                || (mp3.layer == 3 && mp3.version_name == "MPEG1"))) return true;
        if (mp3.status == Mp3Container::Status::Ok && mp3.layer == 3) {
            why_not = "MPEG audio layer III in the low-sampling-frequency "
                      "extension (MPEG-2/2.5) is not decoded";
        } else {
            why_not = "the MPEG audio layer the PES payload names is not identified";
        }
        return false;
    };

    // MPEG-TS: a sync byte every 188 bytes opens it. A video track or an
    // audio track whose codec is not MPEG audio refuses with the name the
    // stream_type table gives; MPEG audio loads with the PTS span.
    if (MpegTsContainer::looks_like_mpegts(data, size)) {
        MpegTsContainer::File ts = MpegTsContainer::parse(data, size);
        if (ts.status != MpegTsContainer::Status::Ok) {
            refuse("MPEG-TS container error: " + ts.error);
            return ans;
        }
        for (const auto& programme : ts.programmes) {
            for (const auto& t : programme.tracks) {
                if (t.kind == MpegTsContainer::TrackKind::Video) {
                    refuse(t.codec_name + " is not decoded");
                    return ans;
                }
                if (t.kind == MpegTsContainer::TrackKind::Audio && !t.samples.empty()) {
                    if (t.stream_type == 0x03 || t.stream_type == 0x04) {
                        std::string why_not;
                        const auto& s = t.samples.front();
                        if (!ts_ps_audio_decodable(data + s.offset + (s.pes_size - s.payload_size),
                                                   s.payload_size, why_not)) {
                            refuse(why_not);
                            return ans;
                        }
                        uint64_t min_pts = 0, max_pts = 0;
                        bool have_pts = false;
                        for (const auto& s2 : t.samples) {
                            if (!s2.has_pts) continue;
                            if (!have_pts) { min_pts = max_pts = s2.pts; have_pts = true; }
                            else {
                                min_pts = std::min(min_pts, s2.pts);
                                max_pts = std::max(max_pts, s2.pts);
                            }
                        }
                        if (!have_pts) {
                            refuse("the MPEG audio PES carries no PTS to span a duration from");
                            return ans;
                        }
                        ans.ok = true;
                        ans.duration_seconds = static_cast<double>(max_pts - min_pts) / 90000.0;
                        return ans;
                    }
                    refuse(t.codec_name + " is not decoded");
                    return ans;
                }
            }
        }
        refuse("a transport stream with no audio track");
        return ans;
    }

    // MPEG-PS: a pack header opens it, same track rules as the TS.
    if (size >= 4 && std::memcmp(data, "\x00\x00\x01\xBA", 4) == 0) {
        MpegPsContainer::File ps = MpegPsContainer::parse(data, size);
        if (ps.status != MpegPsContainer::Status::Ok) {
            refuse("MPEG-PS container error: " + ps.error);
            return ans;
        }
        for (const auto& t : ps.tracks) {
            if (t.kind == MpegPsContainer::TrackKind::Video) {
                refuse(t.codec_name + " is not decoded");
                return ans;
            }
            if (t.kind == MpegPsContainer::TrackKind::Audio && !t.samples.empty()) {
                const bool mpeg_audio = (t.stream_id >= 0xC0 && t.stream_id <= 0xDF);
                if (mpeg_audio) {
                    std::string why_not;
                    const auto& s = t.samples.front();
                    if (!ts_ps_audio_decodable(data + s.offset + (s.pes_size - s.payload_size),
                                               s.payload_size, why_not)) {
                        refuse(why_not);
                        return ans;
                    }
                    uint64_t min_pts = 0, max_pts = 0;
                    bool have_pts = false;
                    for (const auto& s2 : t.samples) {
                        if (!s2.has_pts) continue;
                        if (!have_pts) { min_pts = max_pts = s2.pts; have_pts = true; }
                        else {
                            min_pts = std::min(min_pts, s2.pts);
                            max_pts = std::max(max_pts, s2.pts);
                        }
                    }
                    if (!have_pts) {
                        refuse("the MPEG audio PES carries no PTS to span a duration from");
                        return ans;
                    }
                    ans.ok = true;
                    ans.duration_seconds = static_cast<double>(max_pts - min_pts) / 90000.0;
                    return ans;
                }
                refuse(t.codec_name + " is not decoded");
                return ans;
            }
        }
        refuse("a program stream with no audio track");
        return ans;
    }

    refuse("unrecognized media container");
    return ans;
}

std::string media_resolve_candidate_src(Element& el) {
    if (const std::string s = el.get_attribute("src"); !s.empty()) return s;
    for (const auto& child : el.children()) {
        if (child && child->is_element()) {
            auto* ce = static_cast<Element*>(child.get());
            if (ascii_lower(ce->tag_name()) == "source") {
                if (const std::string s = ce->get_attribute("src"); !s.empty()) return s;
            }
        }
    }
    return {};
}

void media_sync_source(Realm& r, Element& el, bool force = false) {
    JsValue wrapper = wrap(r, el);
    const std::string src = media_resolve_candidate_src(el);
    const std::string loaded = media_slot_string(wrapper, "mediaLoadedSrc");
    if (!force && src == loaded) return;

    media_slot_set_string(wrapper, "mediaLoadedSrc", src);
    if (src.empty()) {
        media_slot_set_number(wrapper, "mediaReadyState", 0.0);
        media_slot_set_number(wrapper, "mediaNetworkState", 0.0);
        media_slot_set_number(wrapper, "mediaDuration", std::numeric_limits<double>::quiet_NaN());
        media_slot_set_string(wrapper, "mediaCurrentSrc", "");
        media_slot_set_number(wrapper, "mediaErrorCode", 0.0);
        media_slot_set_string(wrapper, "mediaErrorMsg", "");
        return;
    }

    const std::string lower_prefix = ascii_lower(src.substr(0, std::min<std::size_t>(src.size(), 5)));
    if (lower_prefix == "data:") {
        // Strip fragment per Fetch data: URL processor contract, then parse
        // the URL itself; the bytes go to the container sniffers.
        std::string_view url(src);
        if (const std::size_t hash = url.find('#'); hash != std::string_view::npos) {
            url = url.substr(0, hash);
        }
        MimeType mime;
        std::string body;
        if (!process_data_url(url, mime, body)) {
            media_slot_set_number(wrapper, "mediaReadyState", 0.0);
            media_slot_set_number(wrapper, "mediaNetworkState", 3.0); // NETWORK_NO_SOURCE
            media_slot_set_number(wrapper, "mediaDuration", std::numeric_limits<double>::quiet_NaN());
            media_slot_set_string(wrapper, "mediaCurrentSrc", "");
            media_slot_set_number(wrapper, "mediaErrorCode", 4.0); // MEDIA_ERR_SRC_NOT_SUPPORTED
            media_slot_set_string(wrapper, "mediaErrorMsg", "Malformed data: URL");
            return;
        }
        const MediaLoadAnswer answer =
            media_load_data_media(reinterpret_cast<const uint8_t*>(body.data()), body.size());
        if (answer.ok) {
            media_slot_set_number(wrapper, "mediaReadyState", 4.0);   // HAVE_ENOUGH_DATA
            media_slot_set_number(wrapper, "mediaNetworkState", 1.0); // NETWORK_IDLE
            media_slot_set_number(wrapper, "mediaDuration", answer.duration_seconds);
            media_slot_set_string(wrapper, "mediaCurrentSrc", src);
            media_slot_set_number(wrapper, "mediaErrorCode", 0.0);
            media_slot_set_string(wrapper, "mediaErrorMsg", "");
            return;
        }
        media_slot_set_number(wrapper, "mediaReadyState", 0.0);
        media_slot_set_number(wrapper, "mediaNetworkState", 3.0); // NETWORK_NO_SOURCE
        media_slot_set_number(wrapper, "mediaDuration", std::numeric_limits<double>::quiet_NaN());
        media_slot_set_string(wrapper, "mediaCurrentSrc", "");
        media_slot_set_number(wrapper, "mediaErrorCode", 4.0); // MEDIA_ERR_SRC_NOT_SUPPORTED
        media_slot_set_string(wrapper, "mediaErrorMsg", answer.refusal);
    }
}

// --- canPlayType ------------------------------------------------------------
//
// canPlayType answers what the machine's installed codec tables answer, not
// what this engine's demux/decode stack does: `audio/wav` says `maybe` even
// though the element loads PCM WAV data URLs, because a browser with the
// same tables could refuse a file this engine loads. `maybe` is exactly the
// answer that is true of every machine ("might be able to play"). Anything
// unrecognized, or a codec the type does not carry, is the empty string.
std::string media_trim(const std::string& text) {
    const std::string::size_type begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return std::string();
    const std::string::size_type end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}
const std::unordered_map<std::string, std::vector<std::string>>& can_play_table() {
    // Prefixes: "avc1.42E01E" is avc1; "mp4a.40.2" is mp4a; "vp09.00.10.08" is vp09.
    static const std::unordered_map<std::string, std::vector<std::string>> table = {
        {"audio/wav", {"1", "pcm"}},
        {"audio/wave", {"1", "pcm"}},
        {"audio/x-wav", {"1", "pcm"}},
        {"audio/mpeg", {"mp3", "mp4a"}},
        {"audio/mp3", {"mp3", "mp4a"}},
        {"audio/ogg", {"vorbis", "opus", "flac"}},
        {"audio/flac", {}},
        {"audio/x-flac", {}},
        {"audio/webm", {"opus", "vorbis"}},
        {"audio/aac", {"aac", "mp4a"}},
        {"audio/mp4", {"mp4a"}},
        {"audio/x-m4a", {"mp4a"}},
        {"video/mp4", {"avc1", "avc3", "mp4v", "mp4a", "vp8", "vp9", "vp09", "av01", "hev1", "hvc1"}},
        {"video/webm", {"vp8", "vp9", "vp09", "av01", "opus", "vorbis"}},
        {"video/ogg", {"theora", "vorbis"}},
    };
    return table;
}
std::string can_play_type(const std::string& input) {
    // Split on ';': the first word is the MIME type, the rest are parameters.
    std::string type;
    std::vector<std::string> codecs;
    bool has_codecs = false;
    const std::string lowered = ascii_lower(input);
    std::string::size_type start = 0;
    for (;;) {
        const std::string::size_type semi = lowered.find(';', start);
        const std::string piece = media_trim(lowered.substr(start, semi == std::string::npos
                                                                   ? std::string::npos
                                                                   : semi - start));
        if (start == 0 && type.empty() && semi == std::string::npos) { type = piece; break; }
        if (type.empty() && piece.find('=') == std::string::npos) {
            type = piece;
        } else {
            const std::string::size_type eq = piece.find('=');
            if (eq != std::string::npos && media_trim(piece.substr(0, eq)) == "codecs") {
                std::string value = media_trim(piece.substr(eq + 1));
                while (value.size() >= 2 && ((value.front() == '"' && value.back() == '"') ||
                                             (value.front() == '\'' && value.back() == '\'')))
                    value = value.substr(1, value.size() - 2);
                // The codecs parameter is a comma-separated list.
                std::string::size_type list_start = 0;
                for (;;) {
                    const std::string::size_type comma = value.find(',', list_start);
                    std::string token = media_trim(value.substr(list_start, comma == std::string::npos
                                                                     ? std::string::npos
                                                                     : comma - list_start));
                    if (token.size() >= 2 && ((token.front() == '"' && token.back() == '"') ||
                                              (token.front() == '\'' && token.back() == '\'')))
                        token = token.substr(1, token.size() - 2);
                    if (!token.empty()) codecs.push_back(token);
                    if (comma == std::string::npos) break;
                    list_start = comma + 1;
                }
                has_codecs = true;
            }
        }
        if (semi == std::string::npos) break;
        start = semi + 1;
    }
    const auto& table = can_play_table();
    const auto it = table.find(type);
    if (it == table.end()) return std::string();
    if (!has_codecs) return "maybe";
    if (codecs.empty()) return std::string();
    for (const std::string& token : codecs) {
        bool ok = false;
        for (const std::string& known : it->second) {
            if (token == known) { ok = true; break; }
            // A dot-separated suffix is the same codec with its profile (avc1.42E01E).
            if (token.size() > known.size() && token.compare(0, known.size(), known) == 0 &&
                token[known.size()] == '.') { ok = true; break; }
        }
        if (!ok) return std::string();
    }
    return "maybe";
}

using Html = ElementMembers<&is_html_node>;

// ---------------------------------------------------------------------------
// Reflection by description
// ---------------------------------------------------------------------------

// Defines reflecting attributes from a compact description: words of the
// form kind:property[:attribute][=default]. Kinds: s string, b boolean,
// l long, u unsigned long, p unsigned long that is never zero, r URL.
void reflect(Iface& I, const char* description) {
    Html H(I);
    for (const std::string& word : split_tokens(description)) {
        std::string spec = word;
        std::string fallback;
        const auto equals = spec.find('=');
        if (equals != std::string::npos) {
            fallback = spec.substr(equals + 1);
            spec = spec.substr(0, equals);
        }
        const char kind = spec[0];
        spec = spec.substr(2);
        std::string property = spec, attribute;
        const auto colon = spec.find(':');
        if (colon != std::string::npos) {
            property = spec.substr(0, colon);
            attribute = spec.substr(colon + 1);
        }
        // The names are copied by what they are handed to.
        const char* name = property.c_str();
        const char* attr = attribute.empty() ? nullptr : attribute.c_str();
        const long number = fallback.empty() ? 0 : std::atol(fallback.c_str());
        switch (kind) {
            case 's': H.string(name, attr); break;
            case 'b': H.flag(name, attr); break;
            case 'l': H.integer(name, number, attr); break;
            case 'u': H.unsigned_integer(name, static_cast<unsigned long>(number), false, attr); break;
            case 'p': H.unsigned_integer(name, static_cast<unsigned long>(number), true, attr); break;
            case 'r': H.url(name, attr); break;
            default: break;
        }
    }
}

void setup_reflecting(Iface& I) {
    if (I.def.data) reflect(I, static_cast<const char*>(I.def.data));
}

// ---------------------------------------------------------------------------
// HTMLElement
// ---------------------------------------------------------------------------

bool has_default_tab_stop(const Element& element) {
    const std::string& tag = element.tag_name();
    if (tag == "a" || tag == "area") return element.has_attribute("href");
    if (tag == "button" || tag == "input" || tag == "select" || tag == "textarea" || tag == "iframe" ||
        tag == "summary") {
        return true;
    }
    if (const std::string* editable = element.attribute("contenteditable")) return ascii_lower(*editable) != "false";
    return false;
}

void define_common_element_members(Iface& I, bool (*accepts)(const Node&)) {
    // What HTML and SVG elements share.
    I.node_accessor(accepts, "style",
        [](Realm& r, Node& self) { return inline_style(r, static_cast<Element&>(self)); },
        [](Realm& r, Node& self, const JsValue& value) { set_inline_css_text(r, static_cast<Element&>(self), to_str(value)); });
    I.node_getter(accepts, "dataset", [](Realm& r, Node& self) {
        auto& element = static_cast<Element&>(self);
        return cached(wrap(r, self), "dataset", [&]() { return make_dataset(r, element); });
    });
    I.node_accessor(accepts, "tabIndex",
        [](Realm&, Node& self) {
            auto& element = static_cast<Element&>(self);
            long value = 0;
            const std::string* text = element.attribute("tabindex");
            if (text && parse_html_integer(*text, value)) return num(static_cast<double>(value));
            return num(!element.is_foreign() && has_default_tab_stop(element) ? 0 : -1);
        },
        [](Realm&, Node& self, const JsValue& value) {
            static_cast<Element&>(self).set_attribute("tabindex", std::to_string(to_long(value)));
        });
    I.node_method(accepts, "focus", 0, [](Realm& r, Node& self, Args) {
        focus_element(r, &static_cast<Element&>(self));
        return undefined();
    });
    I.node_method(accepts, "blur", 0, [](Realm& r, Node& self, Args) {
        auto document = document_of(r, self);
        if (document && document->focused_element().get() == &self) focus_element(r, nullptr, document);
        return undefined();
    });
    I.node_accessor(accepts, "nonce",
        [](Realm&, Node& self) { return str(static_cast<Element&>(self).get_attribute("nonce")); },
        [](Realm&, Node& self, const JsValue& value) { static_cast<Element&>(self).set_attribute("nonce", to_str(value)); });
    I.node_accessor(accepts, "autofocus",
        [](Realm&, Node& self) { return boolean(static_cast<Element&>(self).has_attribute("autofocus")); },
        [](Realm&, Node& self, const JsValue& value) {
            auto& element = static_cast<Element&>(self);
            if (to_bool(value)) element.set_attribute("autofocus", "");
            else element.remove_attribute("autofocus");
        });
    define_event_handlers(I, false);
}

void setup_html_element(Iface& I) {
    Html H(I);
    H.method("attachInternals", 0, [](Realm& r, Element& el, Args) {
        return attach_element_internals(r, el);
    });
    reflect(I, "s:title s:lang b:hidden s:accessKey:accesskey b:inert s:inputMode:inputmode "
               "s:enterKeyHint:enterkeyhint s:autocapitalize");
    H.accessor("popover",
        [](Realm&, Element& el) {
            const std::string mode = el.popover_mode();
            return mode.empty() ? null() : str(mode);
        },
        [](Realm&, Element& el, const JsValue& value) {
            if (value.is_nullish()) el.remove_attribute("popover");
            else el.set_attribute("popover", to_str(value));
        });
    H.method("showPopover", 0, [](Realm& r, Element& el, Args) {
        set_popover_visibility(r, el, true);
        return undefined();
    });
    H.method("hidePopover", 0, [](Realm& r, Element& el, Args) {
        set_popover_visibility(r, el, false);
        return undefined();
    });
    H.method("togglePopover", 0, [](Realm& r, Element& el, Args args) {
        bool open = !el.popover_open();
        if (!args.empty() && !args[0].is_undefined()) {
            if (args[0].is_object_like()) {
                const JsValue force = args[0].get_property("force");
                if (!force.is_undefined()) open = to_bool(force);
            } else open = to_bool(args[0]);
        }
        set_popover_visibility(r, el, open);
        return boolean(el.popover_open());
    });
    H.keyword("dir", {"ltr", "rtl", "auto"}, "", "");
    H.accessor("draggable",
        [](Realm&, Element& el) {
            const std::string value = ascii_lower(el.get_attribute("draggable"));
            if (value == "true") return boolean(true);
            if (value == "false") return boolean(false);
            return boolean(el.tag_name() == "img" || (el.tag_name() == "a" && el.has_attribute("href")));
        },
        [](Realm&, Element& el, const JsValue& value) { el.set_attribute("draggable", to_bool(value) ? "true" : "false"); });
    H.accessor("spellcheck",
        [](Realm&, Element& el) { return boolean(ascii_lower(el.get_attribute("spellcheck")) != "false"); },
        [](Realm&, Element& el, const JsValue& value) { el.set_attribute("spellcheck", to_bool(value) ? "true" : "false"); });
    H.accessor("translate",
        [](Realm&, Element& el) { return boolean(ascii_lower(el.get_attribute("translate")) != "no"); },
        [](Realm&, Element& el, const JsValue& value) { el.set_attribute("translate", to_bool(value) ? "yes" : "no"); });
    H.accessor("contentEditable",
        [](Realm&, Element& el) {
            const std::string* text = el.attribute("contenteditable");
            if (!text) return str("inherit");
            const std::string value = ascii_lower(*text);
            if (value.empty() || value == "true") return str("true");
            if (value == "false") return str("false");
            if (value == "plaintext-only") return str("plaintext-only");
            return str("inherit");
        },
        [](Realm& r, Element& el, const JsValue& value) {
            const std::string text = ascii_lower(to_str(value));
            if (text == "inherit") el.remove_attribute("contenteditable");
            else if (text == "true" || text == "false" || text == "plaintext-only") el.set_attribute("contenteditable", text);
            else throw_dom(r, "SyntaxError", "The value provided ('" + text + "') is not one of 'true', 'false', 'plaintext-only', or 'inherit'.");
        });
    H.getter("isContentEditable", [](Realm&, Element& el) {
        for (std::shared_ptr<Node> at = el.shared_from_this(); at && at->is_element(); at = at->parent()) {
            if (const std::string* text = static_cast<Element&>(*at).attribute("contenteditable")) {
                const std::string value = ascii_lower(*text);
                if (value.empty() || value == "true" || value == "plaintext-only") return boolean(true);
                if (value == "false") return boolean(false);
            }
        }
        return boolean(false);
    });
    // There is no rendered text to return: the text of the tree stands in.
    for (const char* name : {"innerText", "outerText"}) {
        H.accessor(name,
            [](Realm&, Element& el) { return str(el.text_content()); },
            [](Realm&, Element& el, const JsValue& value) { set_text_content(el, to_str_null_empty(value)); });
    }
    H.method("click", 0, [](Realm& r, Element& el, Args) {
        // A disabled control ignores it.
        if (el.has_attribute("disabled") && (el.tag_name() == "button" || el.tag_name() == "input" ||
                                             el.tag_name() == "select" || el.tag_name() == "textarea")) {
            return undefined();
        }
        JsValue event = make_event(r, "PointerEvent", "click", true, true, {{"view", window_of(r)}}, true);
        dispatch(r, wrap(r, el), event, false);
        return undefined();
    });
    // Offsets come from the live layout box; detached elements return 0/null.
    auto ensure_html_layout = [](Realm& r, Element& el) -> bool {
        if (!el.is_connected()) return false;
        if (auto doc = document_of(r, el)) {
            doc->ensure_layout();
        }
        return true;
    };
    H.getter("offsetParent", [ensure_html_layout](Realm& r, Element& el) {
        if (!ensure_html_layout(r, el)) return null();
        if (!el.is_foreign() && (el.tag_name() == "body" || el.tag_name() == "html")) return null();
        const Rect box = el.bounding_box();
        if (box.width <= 0 && box.height <= 0) return null();
        auto document = document_of(r, el);
        return wrap(r, document ? document->body() : nullptr);
    });
    // Phase 1310: the box is painted pixels, and these four answer in the
    // element's own units — the painted pixels divided by its effective
    // zoom, which is what a browser reads under `zoom`.
    H.getter("offsetTop", [ensure_html_layout](Realm& r, Element& el) {
        if (!ensure_html_layout(r, el)) return num(0);
        return num(std::round(el.bounding_box().y / el.effective_zoom()));
    });
    H.getter("offsetLeft", [ensure_html_layout](Realm& r, Element& el) {
        if (!ensure_html_layout(r, el)) return num(0);
        return num(std::round(el.bounding_box().x / el.effective_zoom()));
    });
    H.getter("offsetWidth", [ensure_html_layout](Realm& r, Element& el) {
        if (!ensure_html_layout(r, el)) return num(0);
        return num(std::round(el.bounding_box().width / el.effective_zoom()));
    });
    H.getter("offsetHeight", [ensure_html_layout](Realm& r, Element& el) {
        if (!ensure_html_layout(r, el)) return num(0);
        return num(std::round(el.bounding_box().height / el.effective_zoom()));
    });
    define_common_element_members(I, &is_html_node);
}

// SVGAnimatedString is a live view of an element's class attribute. Keep the
// node and its wrapper alive when script retains the view on its own, just as
// DOMTokenList does. Animation itself is not implemented for this attribute.
struct SvgAnimatedClassState : JsExotic {
    std::shared_ptr<Element> element;
    void trace(Heap& heap) override { trace_node(heap, element.get()); }
};

void setup_svg_animated_string(Iface& I) {
    I.accessor("baseVal", [](Realm&) {
        const auto& state = this_state<SvgAnimatedClassState>("SVGAnimatedString");
        const auto* text = state.element->attribute("class");
        return str(text ? *text : "");
    }, [](Realm&, const JsValue& value) {
        auto& state = this_state<SvgAnimatedClassState>("SVGAnimatedString");
        state.element->set_attribute("class", to_str(value));
    });
    I.getter("animVal", [](Realm&) {
        const auto& state = this_state<SvgAnimatedClassState>("SVGAnimatedString");
        const auto* text = state.element->attribute("class");
        return str(text ? *text : "");
    });
}

// A viewBox has one base rectangle and an animated rectangle. Both are live
// views of the same element. Without SVG animation the animated value follows
// the base, but is a distinct, read-only object.
struct SvgViewBoxState {
    std::shared_ptr<Element> element;
    std::array<float, 4> values{};
    std::string source;
    bool has_attribute{false};
    bool loaded{false};
};

struct SvgAnimatedRectState : JsExotic {
    std::shared_ptr<SvgViewBoxState> box;
    void trace(Heap& heap) override { trace_node(heap, box->element.get()); }
};

// SVG 2 §7.6: `SVGMatrix` is a plain 2x3. Chromium's members are writable on
// the instance -- `m.a = 99` reads back 99 -- so this holds the six values in
// the object and lets a page write them, which is what `SVGRect` does with its
// four. The five operations SVG 2 §7.6 points a page at DOMMatrix for are on
// this interface instead: Chromium's SVGMatrix *is* DOMMatrix and answers
// them, measured in the phase. `DOMMatrix` itself is still not here, so
// `typeof DOMMatrix` is still `undefined`.
struct SvgMatrixState : JsExotic {
    std::array<float, 6> values{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
};

/// `SVGPoint` — DOM4 §4.7, the SVG 1.1 `SVGPoint`: an (x, y) pair with
/// `matrixTransform`. Chromium 158 answers `createSVGPoint()` with a fresh
/// point whose `x` and `y` a script may write, and `new SVGPoint()` with a
/// TypeError: only the factory makes one.
struct SvgPointState : JsExotic {
    float x{0.0f};
    float y{0.0f};
};

/// `DOMMatrix` — DOM4 §4.7: this engine's six-value matrix with the 2D half
/// of that interface, `is2D` beside the members it shares with `SVGMatrix`.
/// The 3D members (`m13` …) and the `…Self` variants are recorded as not
/// here rather than guessed at (phase 943, "What is left").
struct DomMatrixState : SvgMatrixState {
    bool is2d{true};
};

struct SvgRectState : JsExotic {
    // A rectangle either reflects an element's `viewBox` (`box` set) or stands
    // on its own: `getBBox()` and `createSVGRect()` make one with no attribute
    // behind it, whose members a script may still write.
    std::shared_ptr<SvgViewBoxState> box;
    std::array<float, 4> values{};
    bool animated{false};
    void trace(Heap& heap) override { if (box) trace_node(heap, box->element.get()); }
};

bool svg_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }
bool svg_digit(char c) { return c >= '0' && c <= '9'; }

// SVG's number grammar permits adjacent signs and decimal points (1-2 or
// 1.2.3), as well as comma/whitespace separators. strtof alone is not the
// grammar: it would also accept infinities, hex numbers, and NaN.
// SVG's parser accumulates decimal digits in float precision, including
// the successive powers of one tenth. This is observable for values such as
// 0.333333; parsing directly as a double and narrowing rounds differently.
float svg_decimal_float(const std::string& text) {
    std::size_t at = 0;
    bool negative = false;
    if (text[at] == '+' || text[at] == '-') { negative = text[at] == '-'; ++at; }
    float value = 0.0f;
    while (at < text.size() && svg_digit(text[at])) {
        value = value * 10.0f + static_cast<float>(text[at++] - '0');
    }
    if (at < text.size() && text[at] == '.') {
        ++at;
        float scale = 0.1f;
        float fraction = 0.0f;
        while (at < text.size() && svg_digit(text[at])) {
            const float part = static_cast<float>(text[at++] - '0') * scale;
            fraction += part;
            scale *= 0.1f;
        }
        value += fraction;
    }
    if (at < text.size() && (text[at] == 'e' || text[at] == 'E')) {
        const long exponent = std::strtol(text.c_str() + at + 1, nullptr, 10);
        if (exponent < -1000) value = 0.0f;
        else if (exponent > 1000) value = std::numeric_limits<float>::infinity();
        else value *= std::pow(10.0f, static_cast<float>(exponent));
    }
    return negative ? -value : value;
}

bool parse_svg_view_box(const std::string& text, std::array<float, 4>& out) {
    std::array<float, 4> parsed{};
    std::size_t at = 0;
    for (std::size_t i = 0; i < parsed.size(); ++i) {
        while (at < text.size() && svg_space(text[at])) ++at;
        const std::size_t start = at;
        if (at < text.size() && (text[at] == '+' || text[at] == '-')) ++at;
        bool digits = false;
        while (at < text.size() && svg_digit(text[at])) { ++at; digits = true; }
        if (at < text.size() && text[at] == '.') {
            ++at;
            const std::size_t fraction = at;
            while (at < text.size() && svg_digit(text[at])) { ++at; digits = true; }
            if (at == fraction) return false;
        }
        if (!digits) return false;
        if (at < text.size() && (text[at] == 'e' || text[at] == 'E')) {
            ++at;
            if (at < text.size() && (text[at] == '+' || text[at] == '-')) ++at;
            const std::size_t exponent = at;
            while (at < text.size() && svg_digit(text[at])) ++at;
            if (at == exponent) return false;
        }
        const std::string number = text.substr(start, at - start);
        if (!std::isfinite(std::strtof(number.c_str(), nullptr))) return false;
        parsed[i] = svg_decimal_float(number);
        if (!std::isfinite(parsed[i])) return false;
        while (at < text.size() && svg_space(text[at])) ++at;
        if (i + 1 < parsed.size() && at < text.size() && text[at] == ',') ++at;
    }
    if (at != text.size()) return false;
    out = parsed;
    return true;
}

void sync_svg_view_box(SvgViewBoxState& state) {
    const std::string* attribute = state.element->attribute("viewBox");
    if (state.loaded && state.has_attribute == (attribute != nullptr) &&
        (!attribute || *attribute == state.source)) return;
    state.loaded = true;
    state.has_attribute = attribute != nullptr;
    state.source = attribute ? *attribute : std::string();
    state.values = {};
    if (attribute) parse_svg_view_box(*attribute, state.values);
}

// Chromium serializes the float with six significant digits. Fixed notation
// is used from 1e-6 through values below 1e6; exponent notation keeps six
// significant digits and omits leading zeroes in the exponent.
std::string serialize_svg_float(float value) {
    if (std::isnan(value)) return "NaN";
    if (std::isinf(value)) return std::signbit(value) ? "-Infinity" : "Infinity";
    if (value == 0) return "0";
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.5e", static_cast<double>(value));
    std::string text(buffer);
    const auto e = text.find('e');
    const int exponent = std::atoi(text.c_str() + e + 1);
    const bool negative = text[0] == '-';
    std::string mantissa = text.substr(negative ? 1 : 0, e - (negative ? 1 : 0));
    if (exponent < -6 || exponent >= 6) {
        return (negative ? "-" : "") + mantissa + "e" + (exponent >= 0 ? "+" : "-") +
               std::to_string(std::abs(exponent));
    }
    mantissa.erase(1, 1); // decimal point: six digits remain
    const int point = exponent + 1;
    std::string result;
    if (point <= 0) result = "0." + std::string(static_cast<std::size_t>(-point), '0') + mantissa;
    else if (point >= static_cast<int>(mantissa.size())) result = mantissa + std::string(point - mantissa.size(), '0');
    else result = mantissa.substr(0, point) + "." + mantissa.substr(point);
    if (result.find('.') != std::string::npos) {
        while (!result.empty() && result.back() == '0') result.pop_back();
        if (!result.empty() && result.back() == '.') result.pop_back();
    }
    return (negative ? "-" : "") + result;
}

// The operations `SVGMatrix` and `DOMMatrix` share: one definition for both,
// each answering a fresh matrix of the class it was called on — Chromium 158
// answers `DOMMatrix.translate()` with a `DOMMatrix` (`instanceof DOMMatrix`)
// and `SVGMatrix.translate()` with an `SVGMatrix`. Phase 920 measured five
// of them, phase 943 the remaining six, against Chromium 158 (the tables
// are in the phases' docs): each returns a fresh matrix and post-multiplies
// -- `m` then the argument, so `m.translate(1,2)` adds `m`'s own scale to
// its translation. A quarter turn goes through plain cosine and sine without
// the exact zeroes `transform="rotate(90)"` is snapped to (Chromium's
// `rotate(90)` on a matrix answers 1.2e-15 where the attribute answers 0),
// `translate` demands both of its arguments, `scale` takes one and ignores
// the rest, `rotateFromVector` throws the `InvalidAccessError` whenever
// either component is zero — a zero component has no direction to rotate
// from (Chromium 158 throws for `(0,1)` and `(1,0)` as for `(0,0)`, and for
// a `1e-320` x that the `float` conversion zeroes) — and a matrix with no
// inverse throws the `InvalidStateError` the standard names rather than a
// TypeError.
static const auto fresh_matrix = [](Realm& r, const std::array<float, 6>& values) {
    if (state_of<DomMatrixState>(JsValue::current_this())) {
        auto out = std::make_shared<DomMatrixState>();
        out->values = values;
        out->is2d = state_of<DomMatrixState>(JsValue::current_this())->is2d;
        return r.make("DOMMatrix", out);
    }
    auto out = std::make_shared<SvgMatrixState>();
    out->values = values;
    return r.make("SVGMatrix", out);
};
static const auto as_matrix = [](const JsValue& value, const char* what) -> SvgMatrixState* {
    SvgMatrixState* state = state_of<SvgMatrixState>(value);
    if (!state)
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'SVGMatrix': parameter 1 is not of type 'SVGMatrix'.");
    return state;
};
static const auto mine = []() {
    auto& state = this_state<SvgMatrixState>("SVGMatrix");
    return TransformMatrix2D(state.values[0], state.values[1], state.values[2],
                             state.values[3], state.values[4], state.values[5]);
};
static const auto six = [](const TransformMatrix2D& m) {
    return std::array<float, 6>{m.a, m.b, m.c, m.d, m.e, m.f};
};

// The places where a number becomes finite or throws — the landing
// session's third send-back of #943 asked for one, and its fourth drew
// the line the browser draws between them: arguments and a point's
// members are floats (`to_finite_float`, below — tested on the double
// before the narrowing, the fifth send-back's edge), a matrix's members
// are doubles (`to_finite_double`).
// WebIDL's conversion comes first (a numeric string, `null`, `true`, an
// array and an object with a `valueOf` all convert, a `Symbol` throws
// its own TypeError), then Chromium 158's finite check: `scale("x")`,
// `scale(NaN)`, `scale(Infinity)` are the TypeError the browser names.
// SVGMatrix's members and methods read through here; DOMMatrix's are
// unrestricted and do not.
double to_finite_double(const JsValue& value, const std::string& where) {
    const double number = to_double(value);
    if (!std::isfinite(number))
        js_throw_type_error(where + ": The provided double value is non-finite.");
    return number;
}

// The same rule one step later, where the browser applies it: an
// *argument* and a point's member are floats, so the number is narrowed
// first and the check is made on the float — `1e39` is a finite double
// that is no finite float, and Chromium 158 throws the TypeError for
// `scale(1e39)` and `p.x = 1e39` where a double check would let it
// through to an `Infinity` in the result. A matrix's own members are
// doubles in the browser and read `1e39` back, so they stay on the
// double above (their storage here is the recorded float gap).
float to_finite_float(const JsValue& value, const std::string& where) {
    const double number = to_double(value);
    // The browser tests the number before it narrows it: whatever is
    // larger in size than the largest float throws, also where rounding
    // would bring it down to that float (3.4028235e38 is a double a
    // little above FLT_MAX and rounds to it, and Chromium 158 still
    // throws). `!(fabs <= max)` is false for NaN too — both throw.
    if (!(std::fabs(number) <= std::numeric_limits<float>::max()))
        js_throw_type_error(where + ": The provided value is not a finite float.");
    return static_cast<float>(number);
}

// The six members `a`…`f`; the interface's name only reaches a page that
// borrows the accessor and calls it on something else. `finite_only` is
// Chromium 158's split: SVGMatrix takes a finite double — `m.a = 'x'`,
// `= NaN`, `= Infinity` and `= undefined` throw the TypeError while `'5'`,
// `null` and `true` convert — and DOMMatrix, whose members are
// unrestricted, stores the NaN.
void define_matrix_members(Iface& I, const char* interface_name, bool finite_only) {
    static const char* names[] = {"a", "b", "c", "d", "e", "f"};
    for (std::size_t i = 0; i < 6; ++i) {
        I.accessor(names[i], [i, interface_name](Realm&) {
            auto& state = this_state<SvgMatrixState>(interface_name);
            return num(state.values[i]);
        }, [i, interface_name, finite_only](Realm&, const JsValue& value) {
            auto& state = this_state<SvgMatrixState>(interface_name);
            const double number =
                finite_only
                    ? to_finite_double(value, std::string("Failed to set the '") +
                                                  names[i] + "' property on '" +
                                                  interface_name + "'")
                    : to_double(value);
            state.values[i] = static_cast<float>(number);
        });
    }
}

void define_matrix_operations(Iface& I, bool finite_only) {
    // Every float argument of the eleven methods converts once, here:
    // Chromium 158's SVGMatrix throws the TypeError for a value that is
    // not a finite number after conversion, and its DOMMatrix stores the
    // NaN (the split the members have).
    auto arg = [finite_only](const JsValue& value, const char* name) {
        if (finite_only)
            return to_finite_float(value, std::string("Failed to execute '") + name +
                                              "' on 'SVGMatrix'");
        return static_cast<float>(to_double(value));
    };
    I.method("inverse", 0, [](Realm& r, Args) {
        const TransformMatrix2D m = mine();
        const float det = m.a * m.d - m.b * m.c;
        if (det == 0.0f || !std::isfinite(det))
            throw_dom(r, "InvalidStateError", "The matrix is not invertible.");
        return fresh_matrix(r, {m.d / det, -m.b / det, -m.c / det, m.a / det,
                                (m.c * m.f - m.d * m.e) / det, (m.b * m.e - m.a * m.f) / det});
    });
    I.method("multiply", 1, [](Realm& r, Args args) {
        // No argument is a TypeError, not an absent slot: `args[0]` on an
        // empty vector is undefined behaviour, and the landing session's
        // trial of #943 caught this build ending on it (exit 139) where
        // Chromium 158 throws.
        if (args.empty())
            js_throw_type_error("Failed to execute 'multiply' on 'SVGMatrix': "
                                "parameter 1 is not of type 'SVGMatrix'.");
        SvgMatrixState* other = as_matrix(args[0], "multiply");
        const TransformMatrix2D theirs(other->values[0], other->values[1], other->values[2],
                                       other->values[3], other->values[4], other->values[5]);
        return fresh_matrix(r, six(mine().multiply(theirs)));
    });
    I.method("translate", 2, [arg](Realm& r, Args args) {
        require_args(args, 2, "SVGMatrix.translate");
        const auto tx = static_cast<float>(arg(args[0], "translate"));
        const auto ty = static_cast<float>(arg(args[1], "translate"));
        return fresh_matrix(r, six(mine().multiply(TransformMatrix2D::translation(tx, ty))));
    });
    I.method("scale", 1, [arg](Realm& r, Args args) {
        require_args(args, 1, "SVGMatrix.scale");
        const auto s = static_cast<float>(arg(args[0], "scale"));
        return fresh_matrix(r, six(mine().multiply(TransformMatrix2D::scale(s, s))));
    });
    I.method("rotate", 1, [arg](Realm& r, Args args) {
        require_args(args, 1, "SVGMatrix.rotate");
        const double rad = arg(args[0], "rotate") * 3.14159265358979323846 / 180.0;
        const double cs = std::cos(rad);
        const double sn = std::sin(rad);
        const TransformMatrix2D turn(static_cast<float>(cs), static_cast<float>(sn),
                                     static_cast<float>(-sn), static_cast<float>(cs),
                                     0.0f, 0.0f);
        return fresh_matrix(r, six(mine().multiply(turn)));
    });

    // The six of phase 943, as Chromium 158 answers them: `scaleNonUniform`
    // is `scale` with two factors, the two flips negate one axis, the two
    // skews shear by the tangent of their angle, and `rotateFromVector`
    // turns by the direction of the vector — post-multiplied like the rest,
    // with the zero-component `InvalidAccessError` above.
    I.method("scaleNonUniform", 2, [arg](Realm& r, Args args) {
        require_args(args, 2, "SVGMatrix.scaleNonUniform");
        const auto sx = static_cast<float>(arg(args[0], "scaleNonUniform"));
        const auto sy = static_cast<float>(arg(args[1], "scaleNonUniform"));
        return fresh_matrix(r, six(mine().multiply(TransformMatrix2D::scale(sx, sy))));
    });
    I.method("flipX", 0, [](Realm& r, Args) {
        return fresh_matrix(r, six(mine().multiply(TransformMatrix2D::scale(-1.0f, 1.0f))));
    });
    I.method("flipY", 0, [](Realm& r, Args) {
        return fresh_matrix(r, six(mine().multiply(TransformMatrix2D::scale(1.0f, -1.0f))));
    });
    I.method("skewX", 1, [arg](Realm& r, Args args) {
        require_args(args, 1, "SVGMatrix.skewX");
        const double rad = arg(args[0], "skewX") * 3.14159265358979323846 / 180.0;
        return fresh_matrix(r, six(mine().multiply(
            TransformMatrix2D::skew(static_cast<float>(rad), 0.0f))));
    });
    I.method("skewY", 1, [arg](Realm& r, Args args) {
        require_args(args, 1, "SVGMatrix.skewY");
        const double rad = arg(args[0], "skewY") * 3.14159265358979323846 / 180.0;
        return fresh_matrix(r, six(mine().multiply(
            TransformMatrix2D::skew(0.0f, static_cast<float>(rad)))));
    });
    I.method("rotateFromVector", 2, [arg](Realm& r, Args args) {
        require_args(args, 2, "SVGMatrix.rotateFromVector");
        const float x = static_cast<float>(arg(args[0], "rotateFromVector"));
        const float y = static_cast<float>(arg(args[1], "rotateFromVector"));
        if (x == 0.0f || y == 0.0f)
            throw_dom(r, "InvalidAccessError",
                      "rotateFromVector: a component is zero, so the vector has no direction.");
        const double rad = std::atan2(static_cast<double>(y), static_cast<double>(x));
        const double cs = std::cos(rad);
        const double sn = std::sin(rad);
        const TransformMatrix2D turn(static_cast<float>(cs), static_cast<float>(sn),
                                     static_cast<float>(-sn), static_cast<float>(cs),
                                     0.0f, 0.0f);
        return fresh_matrix(r, six(mine().multiply(turn)));
    });
}

void setup_svg_matrix(Iface& I) {
    define_matrix_members(I, "SVGMatrix", true);
    define_matrix_operations(I, true);
}

// `SVGPoint`'s members and `matrixTransform`, on its own prototype —
// Chromium 158 answers `new SVGPoint()` with a TypeError (only
// `createSVGPoint()` makes one) and writes to `x` and `y`.
void setup_svg_point(Iface& I) {
    // Chromium 158 takes a finite double in the point's members too —
    // through the same one place: `p.x = 'a'` throws the TypeError, `'5'`
    // converts, `null` is 0.
    I.accessor("x",
        [](Realm&) { return num(this_state<SvgPointState>("SVGPoint").x); },
        [](Realm&, const JsValue& value) {
            this_state<SvgPointState>("SVGPoint").x =
                to_finite_float(value, "Failed to set the 'x' property on 'SVGPoint'");
        });
    I.accessor("y",
        [](Realm&) { return num(this_state<SvgPointState>("SVGPoint").y); },
        [](Realm&, const JsValue& value) {
            this_state<SvgPointState>("SVGPoint").y =
                to_finite_float(value, "Failed to set the 'y' property on 'SVGPoint'");
        });
    // The point on the right of the matrix: (x·a + y·c + e, x·b + y·d + f),
    // as a fresh SVGPoint. Chromium 158 takes an SVGMatrix — a plain
    // dictionary throws the TypeError the brand check names — and answers a
    // new point, never this one.
    I.method("matrixTransform", 1, [](Realm& r, Args args) {
        require_args(args, 1, "SVGPoint.matrixTransform");
        const auto& self = this_state<SvgPointState>("SVGPoint");
        SvgMatrixState* matrix = state_of<SvgMatrixState>(args[0]);
        if (!matrix)
            js_throw_type_error("Failed to execute 'matrixTransform' on 'SVGPoint': "
                                "parameter 1 is not of type 'SVGMatrix'.");
        const auto& m = matrix->values;
        auto out = std::make_shared<SvgPointState>();
        out->x = self.x * m[0] + self.y * m[2] + m[4];
        out->y = self.x * m[1] + self.y * m[3] + m[5];
        return r.make("SVGPoint", out);
    });
}

// `new DOMMatrix(...)`: no argument is the identity, a six-number sequence
// sets `a`…`f`, a sixteen-number sequence is row-major `m11`…`m44` whose 2D
// members are `m11`, `m12`, `m21`, `m22`, `m41`, `m42` — and which Chromium
// 158 answers as not 2D. Anything else, a number or a three-element
// sequence, is the TypeError WebIDL names; called without `new` the
// interface throws, as Chromium answers (`DOMMatrix([1,0,0,1,0,0])` throws
// there too).
JsValue construct_dom_matrix(Realm& r, const InterfaceDef&, Args args, const JsValue* derived) {
    auto state = std::make_shared<DomMatrixState>();
    if (!args.empty() && !args[0].is_undefined()) {
        if (!args[0].is_array())
            js_throw_type_error("Failed to construct 'DOMMatrix': the argument must be a sequence.");
        const auto& sequence = args[0].array_elements();
        if (sequence.size() == 6) {
            for (std::size_t i = 0; i < 6; ++i)
                state->values[i] = static_cast<float>(to_double(sequence[i]));
            state->is2d = true;
        } else if (sequence.size() == 16) {
            state->values = {static_cast<float>(to_double(sequence[0])),
                             static_cast<float>(to_double(sequence[1])),
                             static_cast<float>(to_double(sequence[4])),
                             static_cast<float>(to_double(sequence[5])),
                             static_cast<float>(to_double(sequence[12])),
                             static_cast<float>(to_double(sequence[13]))};
            state->is2d = false;
        } else {
            js_throw_type_error("Failed to construct 'DOMMatrix': the sequence must have 6 or 16 elements.");
        }
    }
    return r.make("DOMMatrix", state, derived);
}

void setup_dom_matrix(Iface& I) {
    define_matrix_members(I, "DOMMatrix", false);
    define_matrix_operations(I, false);
    // `is2D` is DOMMatrix's own (SVGMatrix has none — Chromium 158 answers
    // `undefined` there): false for a matrix built from sixteen numbers,
    // true for the 2D ones and everything the shared operations keep.
    I.getter("is2D", [](Realm&) {
        return JsValue::make_boolean(this_state<DomMatrixState>("DOMMatrix").is2d);
    });
    // The dictionary's `a`…`f`, with the `m11`… aliases when the short name
    // is absent — Chromium 158 answers `fromMatrix({m11: 3, m22: 4})` as
    // [3,0,0,4,0,0] and `{}` as the identity. The 3D members are not read,
    // recorded in "What is left" rather than guessed at.
    I.static_method("fromMatrix", 1, [](Realm& r, Args args) {
        require_args(args, 1, "DOMMatrix.fromMatrix");
        const JsValue& init = args[0];
        if (!init.is_object_like())
            js_throw_type_error("Failed to execute 'fromMatrix' on 'DOMMatrix': "
                                "parameter 1 is not a dictionary.");
        auto state = std::make_shared<DomMatrixState>();
        auto read = [&](const char* member, const char* alias, double fallback) {
            JsValue value = init.get_property(member);
            if (value.is_undefined()) value = init.get_property(alias);
            if (value.is_undefined()) return fallback;
            return to_double(value);
        };
        state->values[0] = static_cast<float>(read("a", "m11", 1.0));
        state->values[1] = static_cast<float>(read("b", "m12", 0.0));
        state->values[2] = static_cast<float>(read("c", "m21", 0.0));
        state->values[3] = static_cast<float>(read("d", "m22", 1.0));
        state->values[4] = static_cast<float>(read("e", "m41", 0.0));
        state->values[5] = static_cast<float>(read("f", "m42", 0.0));
        state->is2d = true;
        return r.make("DOMMatrix", state);
    });
}

void setup_svg_rect(Iface& I) {
    static const char* names[] = {"x", "y", "width", "height"};
    for (std::size_t i = 0; i < 4; ++i) {
        I.accessor(names[i], [i](Realm&) {
            auto& state = this_state<SvgRectState>("SVGRect");
            if (!state.box) return num(state.values[i]);
            sync_svg_view_box(*state.box);
            return num(state.box->values[i]);
        }, [i](Realm& realm, const JsValue& value) {
            auto& state = this_state<SvgRectState>("SVGRect");
            // WebIDL converts before the read-only animated rectangle refuses.
            const double number = to_double(value);
            const float converted = std::isfinite(number) && std::fabs(number) > std::numeric_limits<float>::max()
                ? std::copysign(std::numeric_limits<float>::infinity(), number)
                : static_cast<float>(number);
            if (state.animated) throw_dom(realm, "NoModificationAllowedError", "The animated rectangle is read-only.");
            if (!state.box) {
                state.values[i] = converted;
                return;
            }
            sync_svg_view_box(*state.box);
            state.box->values[i] = converted;
            std::string text;
            for (float n : state.box->values) {
                if (!text.empty()) text += ' ';
                text += serialize_svg_float(n);
            }
            state.box->element->set_attribute("viewBox", text);
            state.box->source = text;
            state.box->has_attribute = true;
            state.box->loaded = true;
        });
    }
}

void setup_svg_animated_rect(Iface& I) {
    for (const auto& member : {std::pair<const char*, bool>{"baseVal", false}, {"animVal", true}}) {
        const bool animated = member.second;
        I.getter(member.first, [animated](Realm& realm) {
            auto& state = this_state<SvgAnimatedRectState>("SVGAnimatedRect");
            return cached(JsValue::current_this(), animated ? "svgRectAnim" : "svgRectBase", [&]() {
                auto rect = std::make_shared<SvgRectState>();
                rect->box = state.box;
                rect->animated = animated;
                return realm.make("SVGRect", rect);
            });
        });
    }
}

bool is_svg_svg(const Node& node) {
    return is_svg_node(node) && static_cast<const Element&>(node).tag_name() == "svg";
}

// Which SVG elements carry `viewBox`. SVG 2 §7.7: "All elements that establish a
// new viewport ... plus the marker, pattern and view elements have attribute
// viewBox", and each of those interfaces includes SVGFitToViewBox (§4.6.9), the
// mixin whose one attribute is `viewBox`. `g`, `rect` and the rest have none:
// asking them for it is `undefined`, which is what a browser answers.
bool svg_fits_to_view_box(const Node& node) {
    if (!is_svg_node(node)) return false;
    const std::string& tag = static_cast<const Element&>(node).tag_name();
    return tag == "svg" || tag == "symbol" || tag == "marker" || tag == "pattern" || tag == "view";
}

// ---------------------------------------------------------------------------
// SVGLength: a length that remembers the unit it was written in
// ---------------------------------------------------------------------------
//
// The renderer has a length parser already (`SvgRenderer::parse_float_value`),
// but it resolves to pixels on the way in, which is exactly what SVGLength must
// not do: `unitType` and `valueInSpecifiedUnits` are separate observations of
// the same attribute, and `value` is the one that converts. So the length type
// keeps a unit and a numeric factor, and converts only when asked.
//
// The unit table is the CSS one, in SVG 2 §4.5.2's constant order. UNKNOWN (0)
// is not a unit a value can *have*: it is what `unitType` answers for a value
// the grammar knows and the constants do not (`ch`, `calc(...)`, `auto`).
enum class SvgLengthUnit : unsigned short {
    Unknown = 0, Number = 1, Percentage = 2, Ems = 3, Exs = 4, Px = 5,
    Cm = 6, Mm = 7, In = 8, Pt = 9, Pc = 10,
};

// CSS px in one of this unit; the same table `SvgRenderer` uses to paint.
double svg_length_unit_in_px(SvgLengthUnit unit) {
    switch (unit) {
        case SvgLengthUnit::Number: return 1.0;
        case SvgLengthUnit::Ems: return 16.0;         // the initial font size
        case SvgLengthUnit::Exs: return 8.0;          // half an em
        case SvgLengthUnit::Px: return 1.0;
        case SvgLengthUnit::Cm: return 96.0 / 2.54;
        case SvgLengthUnit::Mm: return 96.0 / 25.4;
        case SvgLengthUnit::In: return 96.0;
        case SvgLengthUnit::Pt: return 96.0 / 72.0;
        case SvgLengthUnit::Pc: return 96.0 / 6.0;
        default: return 1.0;
    }
}

const char* svg_length_unit_suffix(SvgLengthUnit unit) {
    switch (unit) {
        case SvgLengthUnit::Percentage: return "%";
        case SvgLengthUnit::Ems: return "em";
        case SvgLengthUnit::Exs: return "ex";
        case SvgLengthUnit::Px: return "px";
        case SvgLengthUnit::Cm: return "cm";
        case SvgLengthUnit::Mm: return "mm";
        case SvgLengthUnit::In: return "in";
        case SvgLengthUnit::Pt: return "pt";
        case SvgLengthUnit::Pc: return "pc";
        default: return "";
    }
}

// A parsed length: the number, and the unit it came with. `scalar` is false for
// a value the SVGLength can read but not express as (unit, number) -- `calc()`
// and anything else the grammar has grown; those report unitType UNKNOWN and
// valueInSpecifiedUnits 0, which is what §4.5.2 says of a non-scalar value.
struct SvgLengthValue {
    SvgLengthUnit unit{SvgLengthUnit::Number};
    float number{0.0f};
    bool scalar{true};
    // The text a non-scalar value came from (`3ch`, `calc(...)`). §4.5.2 says
    // such a value reads unitType UNKNOWN and valueInSpecifiedUnits 0, but the
    // attribute still holds what the page wrote, so it has to survive a round
    // trip through this type rather than being flattened to "".
    std::string source;
};

bool svg_length_unit_from_suffix(const std::string& suffix, SvgLengthUnit& out) {
    static const std::unordered_map<std::string, SvgLengthUnit> s_table = {
        {"", SvgLengthUnit::Number}, {"%", SvgLengthUnit::Percentage},
        {"em", SvgLengthUnit::Ems}, {"ex", SvgLengthUnit::Exs}, {"px", SvgLengthUnit::Px},
        {"cm", SvgLengthUnit::Cm}, {"mm", SvgLengthUnit::Mm}, {"in", SvgLengthUnit::In},
        {"pt", SvgLengthUnit::Pt}, {"pc", SvgLengthUnit::Pc},
    };
    const auto found = s_table.find(suffix);
    if (found == s_table.end()) return false;
    out = found->second;
    return true;
}

// Parse a `<length>` or `<percentage>` the way §4.5.2 describes: one number
// followed by an optional unit. Returns false when the text is not one.
bool parse_svg_length(const std::string& text, SvgLengthValue& out) {
    std::size_t at = 0;
    auto skip = [&]() { while (at < text.size() && svg_space(text[at])) ++at; };
    skip();
    const std::size_t start = at;
    if (at < text.size() && (text[at] == '+' || text[at] == '-')) ++at;
    bool digits = false;
    while (at < text.size() && svg_digit(text[at])) { ++at; digits = true; }
    if (at < text.size() && text[at] == '.') {
        ++at;
        const std::size_t fraction = at;
        while (at < text.size() && svg_digit(text[at])) { ++at; digits = true; }
        if (at == fraction) return false;
    }
    if (!digits) return false;
    if (at < text.size() && (text[at] == 'e' || text[at] == 'E')) {
        // `e` starts an exponent only when digits follow it. In `7em` it is the
        // first letter of the unit, and taking it as an exponent marker makes
        // every `em`/`ex` length unparseable -- the same shape of bug as a
        // greedy `-` in a number list.
        std::size_t look = at + 1;
        if (look < text.size() && (text[look] == '+' || text[look] == '-')) ++look;
        const std::size_t first_digit = look;
        while (look < text.size() && svg_digit(text[look])) ++look;
        if (look > first_digit) at = look;
    }
    const std::string number = text.substr(start, at - start);
    std::string unit;
    while (at < text.size() && !svg_space(text[at])) unit += text[at++];
    skip();
    if (at != text.size()) return false;            // trailing junk
    SvgLengthUnit parsed_unit = SvgLengthUnit::Number;
    if (!svg_length_unit_from_suffix(unit, parsed_unit)) {
        // A unit the constants do not name: readable, but not scalar.
        out.unit = SvgLengthUnit::Unknown;
        out.number = 0.0f;
        out.scalar = false;
        out.source = text;
        return true;
    }
    out.unit = parsed_unit;
    out.number = svg_decimal_float(number);
    out.scalar = true;
    return true;
}

std::string serialize_svg_length(const SvgLengthValue& value) {
    // A non-scalar has no (unit, number) spelling, so the text it was read
    // from is what the attribute keeps. Flattening it to "" would delete a
    // value the DOM can read but not express, which is a loss, not a no-op.
    if (!value.scalar) return value.source;
    return serialize_svg_float(value.number) + svg_length_unit_suffix(value.unit);
}

// The unit a length is read in: a number has no unit to convert, so it is
// already in user units. Percentages resolve against 100 when the object has no
// associated element (§4.5.2: "size is 100").
constexpr double kSvgLengthUnassociatedPercentageBasis = 100.0;

double svg_length_in_user_units(const SvgLengthValue& value) {
    if (!value.scalar) return 0.0;
    if (value.unit == SvgLengthUnit::Percentage) {
        return static_cast<double>(value.number) * 0.01 * kSvgLengthUnassociatedPercentageBasis;
    }
    if (value.unit == SvgLengthUnit::Unknown) return value.number;
    return static_cast<double>(value.number) * svg_length_unit_in_px(value.unit);
}

// A double from script narrowed to the float an SVG length stores, keeping
// the infinities rather than flattening them to a finite number: the WebIDL
// conversion happens before any rule of §4.5.2 reads the value.
float svg_float_from_double(double converted) {
    if (std::isfinite(converted)) return static_cast<float>(converted);
    if (converted > 0) return std::numeric_limits<float>::infinity();
    if (converted < 0) return -std::numeric_limits<float>::infinity();
    return 0.0f;
}

// A length in user units expressed as a number in `unit`. This is the
// direction §4.5.2's `value` setter needs and `convertToSpecifiedUnits` walks:
// user units are the common currency, and a percentage is a share of the
// unassociated basis of 100.
float svg_length_number_in_unit(SvgLengthUnit unit, float user_units) {
    if (unit == SvgLengthUnit::Percentage) {
        return static_cast<float>(static_cast<double>(user_units) / (0.01 * kSvgLengthUnassociatedPercentageBasis));
    }
    if (unit == SvgLengthUnit::Unknown) return user_units;
    return static_cast<float>(static_cast<double>(user_units) / svg_length_unit_in_px(unit));
}

// ---------------------------------------------------------------------------
// SVGLengthList (SVG 2 §4.5.3) and SVGAnimatedLengthList (§4.6.3)
// ---------------------------------------------------------------------------
//
// `x`, `y`, `dx` and `dy` on the text elements hold a *list* of lengths -- one
// per glyph run -- not one length. Phase 395 gave them an SVGAnimatedLength,
// because every other <length> attribute is one; these four are the exception,
// and a single-length model cannot represent them at all: `x="10 20 30"` read
// as a single length reports 0, and a write to it replaces all three positions
// with one.
//
// The list is kept whole. An attribute the list is created from is parsed into
// its values once, when the list is made, and the attribute is re-written from
// them in full when any one of them changes. Serializing the whole list on
// every write is what a browser does -- the attribute stays the single source
// of truth, and `getItem(0).value = 99` rewrites `10 20 30` as `99 20 30`.
struct SvgLengthListValue {
    std::vector<SvgLengthValue> values;
};

// How a list is written back: between entries, a single space. SVG's list
// grammar accepts comma-wsp, but the attribute a browser writes uses spaces
// uniformly, which is also what its own reader expects.
std::string serialize_svg_length_list(const SvgLengthListValue& list) {
    std::string text;
    for (const auto& value : list.values) {
        if (!text.empty()) text += ' ';
        text += serialize_svg_length(value);
    }
    return text;
}

// Parse an SVG list of lengths: `<length>` entries separated by comma-wsp
// (SVG 1.1 §4.2 "comma-wsp"), in either order, with either count. An entry the
// grammar rejects makes the whole attribute invalid, which §4.5.3 says reads
// as an empty list rather than a partial one -- so `x="10 bogus 30"` is no
// list at all, and the attribute is left alone.
bool parse_svg_length_list(const std::string& text, SvgLengthListValue& out) {
    out.values.clear();
    std::size_t at = 0;
    auto skip = [&]() {
        bool jumped = false;
        while (at < text.size() && svg_space(text[at])) { ++at; jumped = true; }
        return jumped;
    };
    skip();
    while (at < text.size()) {
        // The entry's text runs to the next separator, but a comma is a
        // separator too and is not part of any length, so the whole
        // comma-wsp run is scanned here to find where the entry stops.
        const std::size_t start = at;
        while (at < text.size() && !svg_space(text[at]) && text[at] != ',') ++at;
        if (start == at) return false;                  // an empty entry: ",,"
        SvgLengthValue value;
        if (!parse_svg_length(text.substr(start, at - start), value)) return false;
        out.values.push_back(std::move(value));
        const bool spaced = skip();
        if (at < text.size() && text[at] == ',') {
            ++at;
            // comma-wsp may be followed by more whitespace; `10, 20` is one
            // separator, and `10 ,20` too.
            skip();
            if (at == text.size()) return false;        // trailing comma
        } else if (!spaced && at < text.size()) {
            return false;                               // neither comma nor space
        }
    }
    return true;
}

// `preserveAspectRatio`, the other half of SVGFitToViewBox (SVG 2 §8.14.4,
// §8.14.5). The attribute's value is a keyword pair -- `xMidYMid meet` by
// default -- and the DOM exposes it as an SVGPreserveAspectRatio whose `align`
// and `meetOrSlice` are the constants below, living in an
// SVGAnimatedPreserveAspectRatio whose baseVal and animVal disagree only while
// an animation runs (none here, so animVal follows baseVal).
//
// The two halves are not symmetric: `align` is a required keyword, while
// `<meetOrSlice>?` is optional and defaults to `meet`. An attribute the
// grammar rejects falls back to the initial pair `xMidYMid meet`, as §8.14.4
// says ("using the attribute's initial value if it is not present or invalid").
struct SvgPreserveAspectRatioState : JsExotic {
    std::shared_ptr<Element> element;
    bool animated{false};
    void trace(Heap& heap) override { trace_node(heap, element.get()); }
};

struct SvgAnimatedPreserveAspectRatioState : JsExotic {
    std::shared_ptr<Element> element;
    void trace(Heap& heap) override { trace_node(heap, element.get()); }
};

// The alignment keywords in constant order: index 0 is UNKNOWN, which no
// keyword names, so the table starts at NONE.
const char* const kPreserveAspectRatioAlignKeywords[] = {
    nullptr, "none", "xMinYMin", "xMidYMin", "xMaxYMin", "xMinYMid", "xMidYMid", "xMaxYMid",
    "xMinYMax", "xMidYMax", "xMaxYMax",
};
constexpr unsigned short kPreserveAspectRatioAlignInitial = 6;      // xMidYMid
constexpr unsigned short kMeetOrSliceMeet = 1;
constexpr unsigned short kMeetOrSliceSlice = 2;
constexpr unsigned short kMeetOrSliceInitial = kMeetOrSliceMeet;

// Parse the attribute's grammar into the two constants. `defer` is SVG 1.1
// syntax the current specification no longer lists; a value carrying it is
// invalid here and falls back with everything else.
void parse_svg_preserve_aspect_ratio(const std::string& text, unsigned short& align, unsigned short& meet_or_slice) {
    align = kPreserveAspectRatioAlignInitial;
    meet_or_slice = kMeetOrSliceInitial;
    std::size_t at = 0;
    auto skip = [&]() { while (at < text.size() && svg_space(text[at])) ++at; };
    skip();
    const std::size_t start = at;
    while (at < text.size() && !svg_space(text[at])) ++at;
    if (start == at) return;
    const std::string first = text.substr(start, at - start);
    if (first == "none") {
        align = 1;
    } else {
        for (unsigned short i = 2; i <= 10; ++i) {
            if (first == kPreserveAspectRatioAlignKeywords[i]) { align = i; break; }
        }
        if (align == kPreserveAspectRatioAlignInitial && first != "xMidYMid") return;  // invalid
    }
    skip();
    if (at == text.size()) return;
    const std::size_t second = at;
    while (at < text.size() && !svg_space(text[at])) ++at;
    const std::string tail = text.substr(second, at - second);
    if (tail == "meet") meet_or_slice = kMeetOrSliceMeet;
    else if (tail == "slice") meet_or_slice = kMeetOrSliceSlice;
    else return;                                                                    // invalid
    skip();
    if (at != text.size()) return;                                                  // trailing junk
}

void sync_svg_preserve_aspect_ratio(SvgPreserveAspectRatioState& state, unsigned short& align,
                                    unsigned short& meet_or_slice) {
    const std::string* attribute = state.element->attribute("preserveAspectRatio");
    parse_svg_preserve_aspect_ratio(attribute ? *attribute : std::string(), align, meet_or_slice);
}

// Write the pair back as the attribute, in the order and spacing SVG gives it.
void write_svg_preserve_aspect_ratio(Element& element, unsigned short align, unsigned short meet_or_slice) {
    if (align == 0) return;                        // unreachable: the setter refuses UNKNOWN
    // §8.14.4 writes both parts, always: align, one space, then the
    // meet-or-slice keyword. It does not make an exception for `none`, even
    // though the attribute grammar ignores `<meetOrSlice>` after it -- so
    // `none slice` is written and reads back as (`NONE`, `SLICE`), which is
    // what a browser writes too.
    std::string text = kPreserveAspectRatioAlignKeywords[align];
    text += ' ';
    text += meet_or_slice == kMeetOrSliceSlice ? "slice" : "meet";
    element.set_attribute("preserveAspectRatio", text);
}

bool is_svg_preserve_aspect_ratio_holder(const Node& node) {
    return svg_fits_to_view_box(node);
}

// An SVGLength either reflects one entry of an element's attribute
// (`element` and `attribute_name` set) or stands on its own, as
// `createSVGLength()` and `new SVGLength(...)` make one. The reflected kind
// reads and writes the attribute; the standalone kind owns its value.
//
// `index` is which entry of the attribute it reflects. It is 0 for every
// single-length attribute (`rect.x`, `circle.r`), and for the text elements'
// `x`/`y`/`dx`/`dy` it is the position in the list that the item was taken
// from -- `text.x.baseVal.getItem(1)` is an SVGLength reflecting entry 1.
struct SvgLengthState : JsExotic {
    std::shared_ptr<Element> element;
    std::string attribute_name;
    std::size_t index{0};
    SvgLengthValue standalone;
    bool animated{false};
    void trace(Heap& heap) override { if (element) trace_node(heap, element.get()); }
};

struct SvgAnimatedLengthState : JsExotic {
    std::shared_ptr<Element> element;
    std::string attribute_name;
    void trace(Heap& heap) override { trace_node(heap, element.get()); }
};

// The whole attribute as a list, whatever kind it is. Every length-valued
// attribute is read this way: a single length is a list of one, so the two
// kinds differ only in how many entries the text has.
SvgLengthListValue read_svg_length_list(Element& element, const std::string& attribute_name) {
    SvgLengthListValue list;
    const std::string* text = element.attribute(attribute_name);
    // An attribute that is absent or unparseable is an empty list, which is
    // the initial value §4.5.3 gives every SVGLengthList.
    if (text && !parse_svg_length_list(*text, list)) list.values.clear();
    return list;
}

void write_svg_length_list(Element& element, const std::string& attribute_name, const SvgLengthListValue& list) {
    // An empty list has no text, so the attribute is removed: `clear()` on a
    // text element's `x` leaves no `x` behind, which is what a browser does.
    if (list.values.empty()) {
        if (element.has_attribute(attribute_name)) element.remove_attribute(attribute_name);
        return;
    }
    element.set_attribute(attribute_name, serialize_svg_length_list(list));
}

// A list of one that the attribute cannot express is still a list of one: an
// unparseable single length (Phase 395's `3ch`) keeps its source text.
SvgLengthValue read_svg_length(const SvgLengthState& state) {
    if (!state.element || state.attribute_name.empty()) return state.standalone;
    const SvgLengthListValue list = read_svg_length_list(*state.element, state.attribute_name);
    // An attribute that is absent or unparseable reads as 0 user units, which
    // is the initial value §A.1.1 gives every SVGLength; so does an index the
    // list does not have.
    if (state.index >= list.values.size()) return SvgLengthValue{};
    return list.values[state.index];
}

void write_svg_length(const SvgLengthState& state, const SvgLengthValue& value) {
    if (!state.element || state.attribute_name.empty()) return;
    SvgLengthListValue list = read_svg_length_list(*state.element, state.attribute_name);
    // Writing an index the attribute does not have would silently do nothing,
    // so it appends: the list grows to hold what was written.
    while (list.values.size() <= state.index) list.values.push_back(SvgLengthValue{});
    list.values[state.index] = value;
    write_svg_length_list(*state.element, state.attribute_name, list);
}

void setup_svg_length(Iface& I) {
    const std::pair<const char*, double> constants[] = {
        {"SVG_LENGTHTYPE_UNKNOWN", 0}, {"SVG_LENGTHTYPE_NUMBER", 1}, {"SVG_LENGTHTYPE_PERCENTAGE", 2},
        {"SVG_LENGTHTYPE_EMS", 3}, {"SVG_LENGTHTYPE_EXS", 4}, {"SVG_LENGTHTYPE_PX", 5},
        {"SVG_LENGTHTYPE_CM", 6}, {"SVG_LENGTHTYPE_MM", 7}, {"SVG_LENGTHTYPE_IN", 8},
        {"SVG_LENGTHTYPE_PT", 9}, {"SVG_LENGTHTYPE_PC", 10},
    };
    for (const auto& entry : constants) I.constant(entry.first, entry.second);

    I.getter("unitType", [](Realm&) {
        auto& state = this_state<SvgLengthState>("SVGLength");
        return num(static_cast<double>(read_svg_length(state).unit));
    });
    // `value` is in user units; `valueInSpecifiedUnits` is the number as
    // written. They differ for every unit but NUMBER (§4.5.2) -- and so does
    // what a write to each one does. `value = 100` on `x="1cm"` asks for 100
    // user units, which is `2.64583cm`; writing the 100 into the number alone
    // would make it `100cm`, 37.795 times too long. Only the member that is
    // *in specified units* takes the number as written.
    I.accessor("value",
        [](Realm&) {
            auto& state = this_state<SvgLengthState>("SVGLength");
            const SvgLengthValue value = read_svg_length(state);
            if (!value.scalar) return num(0.0);
            return num(svg_length_in_user_units(value));
        },
        [](Realm& realm, const JsValue& assigned) {
            auto& state = this_state<SvgLengthState>("SVGLength");
            const double converted = to_double(assigned);
            const float number = svg_float_from_double(converted);
            if (state.animated) throw_dom(realm, "NoModificationAllowedError", "The animated length is read-only.");
            SvgLengthValue value = read_svg_length(state);
            // §4.5.2: a scalar keeps its unit and takes the length in that
            // unit; a non-scalar value becomes a plain number in user units.
            if (value.scalar) {
                value.number = svg_length_number_in_unit(value.unit, number);
            } else {
                value = SvgLengthValue{SvgLengthUnit::Number, number, true};
            }
            if (!state.element || state.attribute_name.empty()) state.standalone = value;
            else write_svg_length(state, value);
        });
    I.accessor("valueInSpecifiedUnits",
        [](Realm&) {
            auto& state = this_state<SvgLengthState>("SVGLength");
            const SvgLengthValue value = read_svg_length(state);
            return num(value.scalar ? static_cast<double>(value.number) : 0.0);
        },
        [](Realm& realm, const JsValue& assigned) {
            auto& state = this_state<SvgLengthState>("SVGLength");
            const float number = svg_float_from_double(to_double(assigned));
            if (state.animated) throw_dom(realm, "NoModificationAllowedError", "The animated length is read-only.");
            SvgLengthValue value = read_svg_length(state);
            if (value.scalar) value.number = number;
            else value = SvgLengthValue{SvgLengthUnit::Number, number, true};
            if (!state.element || state.attribute_name.empty()) state.standalone = value;
            else write_svg_length(state, value);
        });
    I.accessor("valueAsString",
        [](Realm&) {
            auto& state = this_state<SvgLengthState>("SVGLength");
            return str(serialize_svg_length(read_svg_length(state)));
        },
        [](Realm& realm, const JsValue& assigned) {
            auto& state = this_state<SvgLengthState>("SVGLength");
            const std::string text = to_str(assigned);
            if (state.animated) throw_dom(realm, "NoModificationAllowedError", "The animated length is read-only.");
            SvgLengthValue value;
            if (!parse_svg_length(text, value)) {
                throw_dom(realm, "SyntaxError", "The value is not a length.");
                return;
            }
            if (!state.element || state.attribute_name.empty()) state.standalone = value;
            else write_svg_length(state, value);
        });
    // §4.5.2: UNKNOWN and values past PC are not supported unit types.
    I.method("newValueSpecifiedUnits", 2, [](Realm& realm, Args args) {
        auto& state = this_state<SvgLengthState>("SVGLength");
        const unsigned long unit = to_ulong(args[0]);
        const float number = static_cast<float>(to_double(args[1]));
        if (state.animated) throw_dom(realm, "NoModificationAllowedError", "The animated length is read-only.");
        if (unit == 0 || unit > 10) throw_dom(realm, "NotSupportedError", "Not a length unit type.");
        SvgLengthValue value;
        value.unit = static_cast<SvgLengthUnit>(unit);
        value.number = number;
        value.scalar = true;
        if (!state.element || state.attribute_name.empty()) state.standalone = value;
        else write_svg_length(state, value);
        return undefined();
    });
    // The same absolute length in another unit. A percentage has no absolute
    // length to convert, so it goes through the unassociated basis of 100.
    I.method("convertToSpecifiedUnits", 1, [](Realm& realm, Args args) {
        auto& state = this_state<SvgLengthState>("SVGLength");
        const unsigned long unit = to_ulong(args[0]);
        if (state.animated) throw_dom(realm, "NoModificationAllowedError", "The animated length is read-only.");
        if (unit == 0 || unit > 10) throw_dom(realm, "NotSupportedError", "Not a length unit type.");
        SvgLengthValue value = read_svg_length(state);
        if (!value.scalar) { value = SvgLengthValue{}; }
        else {
            const auto target = static_cast<SvgLengthUnit>(unit);
            value.number = svg_length_number_in_unit(target, static_cast<float>(svg_length_in_user_units(value)));
            value.unit = target;
        }
        if (!state.element || state.attribute_name.empty()) state.standalone = value;
        else write_svg_length(state, value);
        return undefined();
    });
}

void setup_svg_animated_length(Iface& I) {
    for (const auto& member : {std::pair<const char*, bool>{"baseVal", false}, {"animVal", true}}) {
        const bool animated = member.second;
        I.getter(member.first, [animated](Realm& realm) {
            auto& state = this_state<SvgAnimatedLengthState>("SVGAnimatedLength");
            return cached(JsValue::current_this(), animated ? "svgLenAnim" : "svgLenBase", [&]() {
                auto length = std::make_shared<SvgLengthState>();
                length->element = state.element;
                length->attribute_name = state.attribute_name;
                length->index = 0;
                length->animated = animated;
                return realm.make("SVGLength", length);
            });
        });
    }
}

// An item handed to a list mutator. §4.5.3 takes an `SVGLength*`, and a
// browser refuses anything else with a TypeError before the index is even
// looked at; the item's own value is then copied into the list.
SvgLengthValue length_from_item_argument(Realm& realm, const JsValue& value) {
    auto* state = state_of<SvgLengthState>(value);
    if (!state) throw_dom(realm, "TypeError", "The item is not an SVGLength.");
    return read_svg_length(*state);
}

// A list index the interface checks rather than clamps: `getItem`, `removeItem`
// and `replaceItem` all throw IndexSizeError past the end (§4.5.3). WebIDL has
// already converted the argument to unsigned long, so -1 arrives as 4294967295
// and is simply past the end.
std::size_t checked_list_index(Realm& realm, const JsValue& value, std::size_t size) {
    const std::size_t index = static_cast<std::size_t>(to_ulong(value));
    if (index >= size) throw_dom(realm, "IndexSizeError", "The index is greater than the maximum bound.");
    return index;
}

// ---------------------------------------------------------------------------
// SVGLengthList and SVGAnimatedLengthList
// ---------------------------------------------------------------------------
//
// The list is a live view of the attribute, not a copy: `text.x.baseVal` is
// the same object every time it is asked for (§4.6.3's [SameObject]), and the
// values in it are the attribute's. Every mutator therefore reads the
// attribute, changes what it read, and writes the whole attribute back -- so
// an item taken from the list (`getItem(0)`) is connected to the attribute it
// came from: that item is an SVGLength reflecting entry 0, and writing its
// `value` rewrites the list.
//
// `numberOfItems` and `length` are the same number. §4.5.3 gives the list
// both, and a browser answers both.
struct SvgLengthListState : JsExotic {
    std::shared_ptr<Element> element;
    std::string attribute_name;

    SvgLengthListValue read() const {
        if (!element) return SvgLengthListValue{};
        return read_svg_length_list(*element, attribute_name);
    }
    void write(const SvgLengthListValue& list) const {
        if (!element) return;
        write_svg_length_list(*element, attribute_name, list);
    }
    bool get(JsObject*, const std::string& name, JsValue& out) override {
        std::size_t index = 0;
        if (!parse_index(name, index)) return false;
        if (index >= read().values.size()) return false;
        out = make_item(current_realm(), index);
        return true;
    }
    bool has(JsObject*, const std::string& name) override {
        std::size_t index = 0;
        return parse_index(name, index) && index < read().values.size();
    }
    JsExotic::SetResult set(JsObject*, const std::string& name, const JsValue& value) override {
        std::size_t index = 0;
        if (!parse_index(name, index)) return JsExotic::SetResult::NotHandled;
        // The list *does* take an indexed write, of an SVGLength, into the
        // place it names: `list[0] = other` puts `other`'s value at 0 and
        // keeps the count. §4.5.3 gives the interface an indexed setter, and a
        // browser enforces its argument type before the range -- which is why
        // `list[0] = 5` throws a TypeError in sloppy code and not the silent
        // nothing a refused write would be.
        auto* item = state_of<SvgLengthState>(value);
        if (!item) throw_dom(current_realm(), "TypeError", "The value is not an SVGLength.");
        SvgLengthListValue list = read();
        if (index >= list.values.size()) {
            throw_dom(current_realm(), "IndexSizeError", "The index is greater than the maximum bound.");
        }
        list.values[index] = read_svg_length(*item);
        write(list);
        return JsExotic::SetResult::Handled;
    }
    void keys(JsObject*, std::vector<std::string>& out) override {
        const std::size_t count = read().values.size();
        for (std::size_t i = 0; i < count; ++i) out.push_back(std::to_string(i));
    }
    /// A fresh SVGLength reflecting entry `index` of this list's attribute.
    /// A browser answers a new object every time (`getItem(0) !== getItem(0)`),
    /// so there is nothing to cache here.
    JsValue make_item(Realm& realm, std::size_t index) const;
    /// True while this list is an `animVal`: every item it answers is
    /// read-only (§4.6.3, §4.5.2 -- writing one throws).
    bool animated_items{false};
    void trace(Heap& heap) override { if (element) trace_node(heap, element.get()); }
};

struct SvgAnimatedLengthListState : JsExotic {
    std::shared_ptr<Element> element;
    std::string attribute_name;
    void trace(Heap& heap) override { if (element) trace_node(heap, element.get()); }
};

// The item needs a Realm to be made in, which the state does not keep (a state
// can outlive the realm that made it), so it is made from the getter's realm
// and handed the article it reflects.
JsValue SvgLengthListState::make_item(Realm& realm, std::size_t index) const {
    auto state = std::make_shared<SvgLengthState>();
    state->element = element;
    state->attribute_name = attribute_name;
    state->index = index;
    state->animated = animated_items;
    return realm.make("SVGLength", state);
}

void setup_svg_length_list(Iface& I) {
    // §4.5.3's members. `length` is the [LegacyArrayClass] one and
    // `numberOfItems` the SVG 1.1 one; both answer the size, and both are
    // read-only.
    for (const char* name : {"length", "numberOfItems"}) {
        I.getter(name, [](Realm&) {
            auto& state = this_state<SvgLengthListState>("SVGLengthList");
            return num(static_cast<double>(state.read().values.size()));
        });
    }
    I.method("clear", 0, [](Realm&, Args) {
        this_state<SvgLengthListState>("SVGLengthList").write(SvgLengthListValue{});
        return undefined();
    });
    I.method("initialize", 1, [](Realm& realm, Args args) {
        auto& state = this_state<SvgLengthListState>("SVGLengthList");
        SvgLengthListValue list;
        list.values.push_back(length_from_item_argument(realm, args[0]));
        state.write(list);
        return state.make_item(realm, 0);
    });
    I.method("insertItemBefore", 2, [](Realm& realm, Args args) {
        auto& state = this_state<SvgLengthListState>("SVGLengthList");
        SvgLengthListValue list = state.read();
        const SvgLengthValue entry = length_from_item_argument(realm, args[0]);
        // The index is clamped rather than checked (§4.5.3: past the end is
        // the end, and a negative converts to 0 by WebIDL's unsigned long).
        const std::size_t at = std::min(std::size_t(to_ulong(args[1])), list.values.size());
        list.values.insert(list.values.begin() + static_cast<std::ptrdiff_t>(at), entry);
        state.write(list);
        return state.make_item(realm, at);
    });
    I.method("removeItem", 1, [](Realm& realm, Args args) {
        auto& state = this_state<SvgLengthListState>("SVGLengthList");
        SvgLengthListValue list = state.read();
        const std::size_t at = checked_list_index(realm, args[0], list.values.size());
        SvgLengthListValue removed;
        removed.values.push_back(list.values[at]);
        list.values.erase(list.values.begin() + static_cast<std::ptrdiff_t>(at));
        state.write(list);
        // The removed item keeps reading the attribute it no longer belongs to,
        // so it is answered as a length the attribute no longer has: 0.
        auto item = std::make_shared<SvgLengthState>();
        item->standalone = removed.values[0];
        return realm.make("SVGLength", item);
    });
    I.method("appendItem", 1, [](Realm& realm, Args args) {
        auto& state = this_state<SvgLengthListState>("SVGLengthList");
        SvgLengthListValue list = state.read();
        list.values.push_back(length_from_item_argument(realm, args[0]));
        state.write(list);
        return state.make_item(realm, list.values.size() - 1);
    });
    I.method("replaceItem", 2, [](Realm& realm, Args args) {
        auto& state = this_state<SvgLengthListState>("SVGLengthList");
        SvgLengthListValue list = state.read();
        const SvgLengthValue entry = length_from_item_argument(realm, args[0]);
        const std::size_t at = checked_list_index(realm, args[1], list.values.size());
        list.values[at] = entry;
        state.write(list);
        return state.make_item(realm, at);
    });
    I.method("getItem", 1, [](Realm& realm, Args args) {
        auto& state = this_state<SvgLengthListState>("SVGLengthList");
        const std::size_t at = checked_list_index(realm, args[0], state.read().values.size());
        return state.make_item(realm, at);
    });
}

void setup_svg_animated_length_list(Iface& I) {
    for (const auto& member : {std::pair<const char*, bool>{"baseVal", false}, {"animVal", true}}) {
        const bool animated = member.second;
        I.getter(member.first, [animated](Realm& realm) {
            auto& state = this_state<SvgAnimatedLengthListState>("SVGAnimatedLengthList");
            return cached(JsValue::current_this(), animated ? "svgLenListAnim" : "svgLenListBase", [&]() {
                auto list = std::make_shared<SvgLengthListState>();
                list->element = state.element;
                list->attribute_name = state.attribute_name;
                list->animated_items = animated;
                return realm.make("SVGLengthList", list);
            });
        });
    }
}

void setup_svg_preserve_aspect_ratio(Iface& I) {
    const std::pair<const char*, double> constants[] = {
        {"SVG_PRESERVEASPECTRATIO_UNKNOWN", 0}, {"SVG_PRESERVEASPECTRATIO_NONE", 1},
        {"SVG_PRESERVEASPECTRATIO_XMINYMIN", 2}, {"SVG_PRESERVEASPECTRATIO_XMIDYMIN", 3},
        {"SVG_PRESERVEASPECTRATIO_XMAXYMIN", 4}, {"SVG_PRESERVEASPECTRATIO_XMINYMID", 5},
        {"SVG_PRESERVEASPECTRATIO_XMIDYMID", 6}, {"SVG_PRESERVEASPECTRATIO_XMAXYMID", 7},
        {"SVG_PRESERVEASPECTRATIO_XMINYMAX", 8}, {"SVG_PRESERVEASPECTRATIO_XMIDYMAX", 9},
        {"SVG_PRESERVEASPECTRATIO_XMAXYMAX", 10},
        {"SVG_MEETORSLICE_UNKNOWN", 0}, {"SVG_MEETORSLICE_MEET", 1}, {"SVG_MEETORSLICE_SLICE", 2},
    };
    for (const auto& entry : constants) I.constant(entry.first, entry.second);

    for (const auto& member : {std::pair<const char*, bool>{"align", false}, {"meetOrSlice", true}}) {
        const bool is_meet_or_slice = member.second;
        I.accessor(member.first, [is_meet_or_slice](Realm&) {
            auto& state = this_state<SvgPreserveAspectRatioState>("SVGPreserveAspectRatio");
            unsigned short align = 0, meet_or_slice = 0;
            sync_svg_preserve_aspect_ratio(state, align, meet_or_slice);
            return num(static_cast<double>(is_meet_or_slice ? meet_or_slice : align));
        }, [is_meet_or_slice](Realm& realm, const JsValue& value) {
            auto& state = this_state<SvgPreserveAspectRatioState>("SVGPreserveAspectRatio");
            // WebIDL converts to unsigned short before the read-only half refuses.
            const unsigned long converted = to_ulong(value);
            const unsigned short number = static_cast<unsigned short>(converted & 0xFFFF);
            if (state.animated) throw_dom(realm, "NoModificationAllowedError", "The animated value is read-only.");
            unsigned short align = 0, meet_or_slice = 0;
            sync_svg_preserve_aspect_ratio(state, align, meet_or_slice);
            if (is_meet_or_slice) {
                // §8.14.4: a value with no keyword (UNKNOWN, or past SLICE) throws.
                if (number != kMeetOrSliceMeet && number != kMeetOrSliceSlice) {
                    throw_dom(realm, "TypeError", "Not a meet-or-slice keyword.");
                }
                meet_or_slice = number;
            } else {
                // UNKNOWN (0) has no keyword, so it cannot be written either;
                // §8.14.4 rejects anything without an entry in the keyword
                // table, which is 0 and everything past XMAXYMAX.
                if (number == 0 || number > 10) throw_dom(realm, "TypeError", "Not an alignment keyword.");
                align = number;
            }
            write_svg_preserve_aspect_ratio(*state.element, align, meet_or_slice);
        });
    }
}

void setup_svg_animated_preserve_aspect_ratio(Iface& I) {
    for (const auto& member : {std::pair<const char*, bool>{"baseVal", false}, {"animVal", true}}) {
        const bool animated = member.second;
        I.getter(member.first, [animated](Realm& realm) {
            auto& state = this_state<SvgAnimatedPreserveAspectRatioState>("SVGAnimatedPreserveAspectRatio");
            return cached(JsValue::current_this(), animated ? "svgParAnim" : "svgParBase", [&]() {
                auto part = std::make_shared<SvgPreserveAspectRatioState>();
                part->element = state.element;
                part->animated = animated;
                return realm.make("SVGPreserveAspectRatio", part);
            });
        });
    }
}

void setup_svg_fit_to_view_box(Iface& I) {
    // SVGFitToViewBox has two attributes, and both live here: `viewBox` and
    // `preserveAspectRatio` (SVG 2 §4.6.9). The elements that include it are
    // the same five, so one setup serves both.
    I.node_getter(&is_svg_preserve_aspect_ratio_holder, "preserveAspectRatio", [](Realm& realm, Node& node) {
        return cached(wrap(realm, node), "svgPAR", [&]() {
            auto state = std::make_shared<SvgAnimatedPreserveAspectRatioState>();
            state->element = shared(static_cast<Element&>(node));
            return realm.make("SVGAnimatedPreserveAspectRatio", state);
        });
    });
    I.node_getter(&svg_fits_to_view_box, "viewBox", [](Realm& realm, Node& node) {
        return cached(wrap(realm, node), "svgViewBox", [&]() {
            auto state = std::make_shared<SvgAnimatedRectState>();
            state->box = std::make_shared<SvgViewBoxState>();
            state->box->element = shared(static_cast<Element&>(node));
            return realm.make("SVGAnimatedRect", state);
        });
    });
}

// A graphics element's bounding box: the geometry the layout gave it, as an
// SVGRect of its own. SVG 2 §4.4.2 defines it in current user space; with no
// transforms implemented that is the painted border box, which is what the
// layout already computes for getBoundingClientRect.
bool is_svg_graphics_element(const Node& node) {
    if (!is_svg_node(node)) return false;
    const std::string& tag = static_cast<const Element&>(node).tag_name();
    // `defs` and `switch` are SVGGraphicsElement in Chromium 158 -- their
    // `getBBox()` answers the content inside -- while `clipPath`, `mask`,
    // `pattern`, `marker`, `title` and the gradients are not: their
    // `getBBox` is a TypeError there, as this predicate answers.
    return tag == "svg" || tag == "symbol" || tag == "marker" || tag == "pattern" || tag == "view" ||
           tag == "g" || tag == "rect" || tag == "circle" || tag == "ellipse" || tag == "line" ||
           tag == "path" || tag == "polygon" || tag == "polyline" || tag == "text" || tag == "tspan" ||
           tag == "textPath" || tag == "use" || tag == "image" || tag == "foreignObject" || tag == "a" ||
           tag == "defs" || tag == "switch";
}

// The geometry attributes that are lengths, and the elements that carry each.
// SVG 2 gives every one of these an SVGAnimatedLength, so `el.x` is an object
// whose baseVal is an SVGLength -- not a number, and not undefined.
bool svg_length_attribute(const std::string& tag, const std::string& attribute) {
    static const std::unordered_map<std::string, std::vector<std::string>> s_table = {
        {"svg", {"x", "y", "width", "height"}},
        {"rect", {"x", "y", "width", "height", "rx", "ry"}},
        {"circle", {"cx", "cy", "r"}},
        {"ellipse", {"cx", "cy", "rx", "ry"}},
        {"line", {"x1", "y1", "x2", "y2"}},
        {"image", {"x", "y", "width", "height"}},
        {"use", {"x", "y", "width", "height"}},
        {"foreignObject", {"x", "y", "width", "height"}},
        {"pattern", {"x", "y", "width", "height"}},
        {"marker", {"refX", "refY", "markerWidth", "markerHeight"}},
        {"filter", {"x", "y", "width", "height"}},
        {"mask", {"x", "y", "width", "height"}},
        {"feImage", {"x", "y", "width", "height"}},
        // `text`, `tspan` and `textPath` are *not* here: their `x` and `y` are
        // SVGAnimatedLengthLists (§4.6.3), not single lengths. Phase 395 put
        // them in this table, which made `x="10 20 30"` read as one length --
        // 0 -- and a write to it replace all three positions with one.
    };
    const auto found = s_table.find(tag);
    if (found == s_table.end()) return false;
    for (const auto& name : found->second) {
        if (name == attribute) return true;
    }
    return false;
}
// Every length-valued geometry attribute, as an SVGAnimatedLength. The getter
// is installed once per interface and answers for whichever attributes that
// interface's elements actually carry (`svg_length_attribute`), so `rect.rx`
// exists and `circle.rx` does not.
void setup_svg_length_attributes(Iface& I) {
    static const char* const kLengthAttributes[] = {
        "x", "y", "width", "height", "rx", "ry", "cx", "cy", "r", "x1", "y1", "x2", "y2",
        "refX", "refY", "markerWidth", "markerHeight",
    };
    for (const char* attribute : kLengthAttributes) {
        const std::string name = attribute;
        // `text` and `tspan` do not carry a single length called `x` or `y`:
        // theirs are lists, installed by setup_svg_text_positioning_element on
        // the interface that inherits this one. The getter stays out of their
        // way so the two setups cannot answer for the same name, whichever
        // order the prototypes are built in.
        if (name == "x" || name == "y") {
            I.node_getter(&is_svg_node, attribute, [name](Realm& realm, Node& node) {
                auto& element = static_cast<Element&>(node);
                const std::string tag = element.tag_name();
                if (tag == "text" || tag == "tspan") return JsValue();
                if (!svg_length_attribute(tag, name)) return JsValue();
                return cached(wrap(realm, node), "svgLen:" + name, [&]() {
                    auto state = std::make_shared<SvgAnimatedLengthState>();
                    state->element = shared(element);
                    state->attribute_name = name;
                    return realm.make("SVGAnimatedLength", state);
                });
            });
            continue;
        }
        // The interface this getter belongs to is not known here, so the
        // element decides: a tag that does not carry the attribute in SVG 2
        // does not have it at all, and asking answers `undefined`.
        I.node_getter(&is_svg_node, attribute, [name](Realm& realm, Node& node) {
            auto& element = static_cast<Element&>(node);
            // Only the elements SVG 2 gives this attribute carry it; asking a
            // `<circle>` for `rx` answers undefined, as a browser does.
            if (!svg_length_attribute(element.tag_name(), name)) return JsValue();
            return cached(wrap(realm, node), "svgLen:" + name, [&]() {
                auto state = std::make_shared<SvgAnimatedLengthState>();
                state->element = shared(element);
                state->attribute_name = name;
                return realm.make("SVGAnimatedLength", state);
            });
        });
    }
}


// `SVGTextPositioningElement`'s four lists (SVG 2 §4.6.3): `x` and `y` place
// each glyph run, `dx` and `dy` shift it. All four are SVGAnimatedLengthLists
// and all four are read and written through the attribute, so one setup serves
// both elements that have them, `text` and `tspan`.
//
// `rotate` sits beside them as an SVGAnimatedNumberList (§4.6.3); it is a list
// of numbers rather than lengths and is not built here.
void setup_svg_text_positioning_element(Iface& I) {
    for (const char* attribute : {"x", "y", "dx", "dy"}) {
        const std::string name = attribute;
        I.node_getter(&is_svg_node, attribute, [name](Realm& realm, Node& node) {
            auto& element = static_cast<Element&>(node);
            return cached(wrap(realm, node), "svgLenList:" + name, [&]() {
                auto state = std::make_shared<SvgAnimatedLengthListState>();
                state->element = shared(element);
                state->attribute_name = name;
                return realm.make("SVGAnimatedLengthList", state);
            });
        });
    }
}

// `textLength` (SVG 2 §10.3.4) is an SVGAnimatedLength on `text` and
// `tspan`: the declared total advance of the element's glyphs, the value
// `layout_text_chunks` adjusts them to.
void setup_svg_text_length_attribute(Iface& I) {
    I.node_getter(&is_svg_node, "textLength", [](Realm& realm, Node& node) {
        auto& element = static_cast<Element&>(node);
        const std::string tag = element.tag_name();
        if (tag != "text" && tag != "tspan") return JsValue();
        return cached(wrap(realm, node), "svgLen:textLength", [&]() {
            auto state = std::make_shared<SvgAnimatedLengthState>();
            state->element = shared(element);
            state->attribute_name = "textLength";
            return realm.make("SVGAnimatedLength", state);
        });
    });
}

void setup_svg_text_element(Iface& I) {
    setup_svg_length_attributes(I);
    setup_svg_text_positioning_element(I);
    setup_svg_text_length_attribute(I);
}

void setup_svg_tspan_element(Iface& I) {
    setup_svg_length_attributes(I);
    setup_svg_text_positioning_element(I);
    setup_svg_text_length_attribute(I);
}

void setup_svg_text_path_element(Iface& I) {
    // `SVGTextPathElement` inherits `SVGTextContentElement` directly, not
    // `SVGTextPositioningElement`: a text path takes its positions from the
    // path, so it has none of the four lists, and a browser answers all four
    // as absent. Only `text` and `tspan` carry them.
    setup_svg_length_attributes(I);
}

// `getBBox()` is the box of the geometry the element *draws*, in its own user
// space, with its own transform excluded and its children's included (SVG 2
// §8.10). It is not a layout box -- an SVG element has none, and Phase 374
// shipped this reading `Element::bounding_box()`, the HTML layout border box,
// which is empty for every SVG element. Every call answered 0,0,0,0.
//
// The box comes from the renderer's own geometry, so what a page measures and
// what the painter draws cannot drift apart.
void setup_svg_graphics_element(Iface& I) {
    I.node_method(&is_svg_graphics_element, "getBBox", 0, [](Realm& realm, Node& node, Args) {
        auto rect = std::make_shared<SvgRectState>();
        const SvgUserBBox box = svg_element_bbox(shared(static_cast<Element&>(node)));
        rect->values = {box.x, box.y, box.width, box.height};
        return realm.make("SVGRect", rect);
    });

    // SVG 2 §5.13.4. The matrix is the one the painter composes, so a page that
    // asks where an element's user space sits and the renderer that draws it
    // there cannot disagree.
    //
    // `getScreenCTM` adds the viewport's own position on the page. This engine
    // answers the `<svg>` box's own origin there -- the client coordinates a
    // page inside it begins from -- and does not add the box's offset from the
    // document, which no layout here reports for an element inside an SVG. That
    // partial answer is recorded in the phase and the task row rather than
    // guessed at.
    I.node_method(&is_svg_graphics_element, "getCTM", 0, [](Realm& realm, Node& node, Args) {
        const SvgCtm ctm = svg_element_ctm(shared(static_cast<Element&>(node)));
        auto matrix = std::make_shared<SvgMatrixState>();
        matrix->values = {ctm.a, ctm.b, ctm.c, ctm.d, ctm.e, ctm.f};
        return realm.make("SVGMatrix", matrix);
    });
    I.node_method(&is_svg_graphics_element, "getScreenCTM", 0, [](Realm& realm, Node& node, Args) {
        const SvgCtm ctm = svg_element_ctm(shared(static_cast<Element&>(node)));
        auto matrix = std::make_shared<SvgMatrixState>();
        // Not `getCTM()`'s matrix with the box added: a nested `<svg>` is a
        // viewport `getCTM()` stops at, and the way to the page runs through
        // every viewport, so the full composition is the one to offset.
        matrix->values = {ctm.full_a, ctm.full_b, ctm.full_c, ctm.full_d, ctm.full_e, ctm.full_f};
        // The viewport's own place on the page. An element *inside* an SVG has
        // no layout box, so the offset comes from the `<svg>` root, which does:
        // its client box plus any scroll, exactly as `getBoundingClientRect`
        // composes it. A root that has no box on the page (detached, or a
        // document with no layout yet) contributes no offset, which is what a
        // client coordinate system beginning at zero would answer.
        if (auto root = ctm.viewport_root) {
            if (root->is_connected()) {
                if (auto document = document_of(realm, *root)) {
                    document->ensure_layout();
                    if (root->has_layout_box()) {
                        const Rect box = root->bounding_box();
                        matrix->values[4] += box.x - document->scroll_x();
                        matrix->values[5] += box.y - document->scroll_y();
                    }
                }
            }
        }
        return realm.make("SVGMatrix", matrix);
    });
}

// `createSVGRect()` is SVGSVGElement's, SVG 2 §5.13.2: a fresh empty rect.
void setup_svg_marker_element(Iface& I) {
    setup_svg_fit_to_view_box(I);
    setup_svg_length_attributes(I);
}

void setup_svg_svg_element(Iface& I) {
    setup_svg_fit_to_view_box(I);
    setup_svg_length_attributes(I);
    I.method("createSVGRect", 0, [](Realm& realm, Args) {
        return realm.make("SVGRect", std::make_shared<SvgRectState>());
    });
    // `createSVGMatrix()` and `createSVGPoint()` are SVGSVGElement's, not
    // SVGElement's: Chromium 158 answers both on an `<svg>` and throws a
    // TypeError on a `<rect>`. Both are `undefined` against `function` in
    // task 935's table (phase 943); each call answers a fresh object.
    I.method("createSVGMatrix", 0, [](Realm& realm, Args) {
        return realm.make("SVGMatrix", std::make_shared<SvgMatrixState>());
    });
    I.method("createSVGPoint", 0, [](Realm& realm, Args) {
        return realm.make("SVGPoint", std::make_shared<SvgPointState>());
    });
}


void setup_svg_element(Iface& I) {
    I.node_getter(&is_svg_node, "className", [](Realm& r, Node& self) {
        return cached(wrap(r, self), "svgClassName", [&]() {
            auto state = std::make_shared<SvgAnimatedClassState>();
            state->element = shared(static_cast<Element&>(self));
            return r.make("SVGAnimatedString", state);
        });
    });
    I.node_getter(&is_svg_node, "ownerSVGElement", [](Realm& r, Node& self) {
        for (auto at = self.parent(); at && at->is_element(); at = at->parent()) {
            auto& element = static_cast<Element&>(*at);
            if (element.element_namespace() == ElementNamespace::SVG && element.tag_name() == "svg") return wrap(r, at);
        }
        return null();
    });
    I.node_getter(&is_svg_node, "viewportElement", [](Realm& r, Node& self) {
        for (auto at = self.parent(); at && at->is_element(); at = at->parent()) {
            auto& element = static_cast<Element&>(*at);
            if (element.element_namespace() == ElementNamespace::SVG && element.tag_name() == "svg") return wrap(r, at);
        }
        return null();
    });
    define_common_element_members(I, &is_svg_node);
}

// ---------------------------------------------------------------------------
// Links: a and area
// ---------------------------------------------------------------------------

// The URL a link points at: its href read against the document's address.
// False for a link with no href, or one that is not a URL.
bool link_url(Realm& r, Element& el, Url& url) {
    const std::string* href = el.attribute("href");
    return href && parse_url(r, el, *href, url);
}

// One part of a link's URL, to read and to assign: `a.pathname = '/x'`
// rewrites the href attribute. `absent` is what a link without a URL says.
void define_link_part(Iface& I, const char* name, std::string (Url::*get)() const,
                      void (Url::*set)(std::string_view), const char* absent = "") {
    ElementMembers<&is_hyperlink> L(I);
    L.accessor(name,
        [get, absent](Realm& r, Element& el) {
            Url url;
            return str(link_url(r, el, url) ? (url.*get)() : std::string(absent));
        },
        [set](Realm& r, Element& el, const JsValue& value) {
            Url url;
            if (!link_url(r, el, url)) return;
            (url.*set)(to_str(value));
            el.set_attribute("href", url.href());
        });
}

void setup_hyperlink(Iface& I) {
    ElementMembers<&is_hyperlink> L(I);
    L.accessor("href",
        [](Realm& r, Element& el) {
            const std::string* href = el.attribute("href");
            return str(href ? resolve_url(r, el, *href) : std::string());
        },
        [](Realm&, Element& el, const JsValue& value) { el.set_attribute("href", to_str(value)); });
    L.method("toString", 0, [](Realm& r, Element& el, Args) {
        const std::string* href = el.attribute("href");
        return str(href ? resolve_url(r, el, *href) : std::string());
    });
    L.getter("origin", [](Realm& r, Element& el) {
        Url url;
        return str(link_url(r, el, url) ? url.origin() : std::string());
    });
    define_link_part(I, "protocol", &Url::protocol, &Url::set_protocol, ":");
    define_link_part(I, "host", &Url::host_and_port, &Url::set_host);
    define_link_part(I, "hostname", &Url::hostname, &Url::set_hostname);
    define_link_part(I, "port", &Url::port_text, &Url::set_port);
    define_link_part(I, "pathname", &Url::pathname, &Url::set_pathname);
    define_link_part(I, "search", &Url::search, &Url::set_search);
    define_link_part(I, "hash", &Url::hash, &Url::set_hash);
    L.accessor("username",
        [](Realm& r, Element& el) {
            Url url;
            return str(link_url(r, el, url) ? url.username : std::string());
        },
        [](Realm& r, Element& el, const JsValue& value) {
            Url url;
            if (!link_url(r, el, url)) return;
            url.set_username(to_str(value));
            el.set_attribute("href", url.href());
        });
    L.accessor("password",
        [](Realm& r, Element& el) {
            Url url;
            return str(link_url(r, el, url) ? url.password : std::string());
        },
        [](Realm& r, Element& el, const JsValue& value) {
            Url url;
            if (!link_url(r, el, url)) return;
            url.set_password(to_str(value));
            el.set_attribute("href", url.href());
        });
    L.token_list("relList", "rel", {"noreferrer", "noopener", "opener"});
    reflect(I, "s:target s:download s:ping s:rel s:hreflang s:type s:referrerPolicy:referrerpolicy s:name s:rev "
               "s:charset s:coords s:shape s:alt b:noHref:nohref");
    L.accessor("text",
        [](Realm&, Element& el) { return str(el.text_content()); },
        [](Realm&, Element& el, const JsValue& value) { set_text_content(el, to_str(value)); });
}

// ---------------------------------------------------------------------------
// Images, scripts, canvas, media
// ---------------------------------------------------------------------------

void setup_image(Iface& I) {
    ElementMembers<&is_image> M(I);
    reflect(I, "s:alt r:src s:srcset s:sizes s:useMap:usemap b:isMap:ismap s:name s:align s:border s:decoding "
               "s:referrerPolicy:referrerpolicy r:longDesc:longdesc r:lowsrc u:hspace u:vspace");
    M.keyword("loading", {"lazy", "eager"}, "eager", "eager");
    M.accessor("crossOrigin",
        [](Realm&, Element& el) { return nullable_str(el.attribute("crossorigin")); },
        [](Realm&, Element& el, const JsValue& value) {
            if (value.is_nullish()) el.remove_attribute("crossorigin");
            else el.set_attribute("crossorigin", to_str(value));
        });
    // `width` and `height` reflect the attributes; when an attribute is absent
    // they answer the laid-out **content box**, not the border box and not the
    // picture's pixels. Chromium 158 on a 40 by 20 picture with
    // `padding: 10%` in a 200px block paints an 80 by 60 box and answers
    // `img.width` 40; `width:60px;height:10px` answers 60 and 10; and
    // `width:60px` on the same picture, with no height to give it one, answers
    // 60 and **0** — not the 20 the pixels are high, which is why the fallback
    // is the box and not the intrinsic size.
    for (const char* name : {"width", "height"}) {
        const std::string attribute = name;
        M.accessor(name,
            [attribute](Realm&, Element& el) {
                unsigned long value = 0;
                const std::string* text = el.attribute(attribute);
                if (text && parse_html_non_negative_integer(*text, value)) return num(static_cast<double>(value));
                const std::shared_ptr<ImageData> image = load_image_for_element(el);
                // The used **content box** (CSSOM "resolved values"), with one
                // exception the browser makes: a picture laid out at its own
                // intrinsic size answers that size instead. The two are the
                // same number whenever no edge is in play, which is why `main`
                // could answer the border box for years and only this phase's
                // `padding` work showed the difference. Chromium 158 on a 40
                // by 20 picture:
                //
                //   padding:5px border:2px (either box-sizing)   40 20
                //   no declaration at all                        40 20
                //   width:60px;height:10px                       60 10
                //   width:60px  (no height: 30 high, no width)    60 30
                //   padding:10%  (80 by 60 box)                  40 20
                const EdgeSizes border = el.layout_border();
                const EdgeSizes padding = el.layout_padding();
                const bool edges = attribute == "width"
                    ? border.left + border.right + padding.left + padding.right > 0.0f
                    : border.top + border.bottom + padding.top + padding.bottom > 0.0f;
                if (image && el.image_intrinsic_size_written() && !edges) {
                    return num(static_cast<double>(attribute == "width" ? image->width : image->height));
                }
                const float outer = attribute == "width" ? el.bounding_box().width : el.bounding_box().height;
                const float edge_sum = attribute == "width"
                    ? border.left + border.right + padding.left + padding.right
                    : border.top + border.bottom + padding.top + padding.bottom;
                return num(std::round(std::max(0.0f, outer - edge_sum)));
            },
            [attribute](Realm&, Element& el, const JsValue& value) {
                el.set_attribute(attribute, std::to_string(to_ulong(value)));
            });
    }
    M.getter("naturalWidth", [](Realm&, Element& el) {
        const std::shared_ptr<ImageData> image = load_image_for_element(el);
        return num(image ? static_cast<double>(image->width) : 0.0);
    });
    M.getter("naturalHeight", [](Realm&, Element& el) {
        const std::shared_ptr<ImageData> image = load_image_for_element(el);
        return num(image ? static_cast<double>(image->height) : 0.0);
    });
    M.getter("complete", [](Realm&, Element& el) {
        return boolean(image_element_complete(el));
    });
    M.getter("currentSrc", [](Realm&, Element&) { return str(""); });
    M.getter("x", [](Realm&, Element& el) { return num(std::round(el.bounding_box().x)); });
    M.getter("y", [](Realm&, Element& el) { return num(std::round(el.bounding_box().y)); });
    M.method("decode", 0, [](Realm& r, Element&, Args) {
        JsValue promise = r.window.is_object() ? r.window.get_property("Promise") : JsValue();
        if (!promise.is_function()) return undefined();
        return js_call(promise.get_property("resolve"), promise, {});
    });
}

void setup_script(Iface& I) {
    ElementMembers<&is_script> S(I);
    reflect(I, "r:src s:type b:noModule:nomodule b:defer s:charset s:event s:htmlFor:for s:integrity "
               "s:referrerPolicy:referrerpolicy");
    S.accessor("async",
        [](Realm& r, Element& el) {
            if (el.has_attribute("async")) return boolean(true);
            // A script made by createElement loads asynchronously unless told otherwise.
            const JsValue* flag = el.script_object() ? slot(wrap(r, el), "sync") : nullptr;
            const JsValue* made = el.script_object() ? slot(wrap(r, el), "runnable") : nullptr;
            return boolean(made != nullptr && flag == nullptr);
        },
        [](Realm& r, Element& el, const JsValue& value) {
            set_slot(wrap(r, el), "sync", boolean(true));
            if (to_bool(value)) el.set_attribute("async", "");
            else el.remove_attribute("async");
        });
    S.accessor("crossOrigin",
        [](Realm&, Element& el) { return nullable_str(el.attribute("crossorigin")); },
        [](Realm&, Element& el, const JsValue& value) {
            if (value.is_nullish()) el.remove_attribute("crossorigin");
            else el.set_attribute("crossorigin", to_str(value));
        });
    S.accessor("text",
        [](Realm&, Element& el) {
            std::string text;
            for (const auto& child : el.children()) {
                if (child->is_text()) text += character_data(*child);
            }
            return str(text);
        },
        [](Realm&, Element& el, const JsValue& value) { set_text_content(el, to_str(value)); });
    I.static_method("supports", 1, [](Realm&, Args args) {
        const std::string type = to_str(js_arg(args, 0));
        return boolean(type == "classic" || type == "module");
    });
}

// ---------------------------------------------------------------------------
// ImageData
// ---------------------------------------------------------------------------
//
// HTML §4.12.5: the four-byte-per-pixel block a canvas reads out and writes
// back. Until Phase 139 `createImageData` answered a plain object whose `data`
// was an Array of numbers, `getImageData` did the same, `putImageData` wrote
// the whole image whatever rectangle was asked for, and `ImageData` itself did
// not exist — so `data instanceof Uint8ClampedArray` was false and a script
// could not build one to hand to a canvas. The bytes now live in a real
// `Uint8ClampedArray` (there was none to put them in before Phase 106) and the
// interface is the one the standard describes.

/// 16M pixels, the same ceiling the C++ side keeps: an area past it is refused
/// rather than allocated.
constexpr unsigned long long kMaxImageDataPixels = 16ull * 1024ull * 1024ull;

struct ImageDataState : JsExotic {
    unsigned long width{0};
    unsigned long height{0};
    /// The colour space the pixels are in. This engine has one, sRGB, and
    /// refuses the other the standard names rather than answering for a
    /// conversion it cannot make.
    std::string color_space{"srgb"};
    /// The pixels: 4 * width * height bytes of RGBA, a Uint8ClampedArray.
    JsValue data;
    void trace(Heap& heap) override { heap.mark_value(data); }
};

ImageDataState* image_data_of(const JsValue& value) { return state_of<ImageDataState>(value); }

ImageDataState& this_image_data() { return this_state<ImageDataState>("ImageData"); }

/// WebIDL `unsigned long`: any number, brought into range. A negative or a
/// fractional one is not refused here; the size check below refuses what it
/// makes impossible.
unsigned long to_unsigned_long(const JsValue& value) {
    double number = to_double(value);
    if (!std::isfinite(number)) return 0;
    number = std::trunc(number);
    const double modulo = std::fmod(number, 4294967296.0);
    const double in_range = modulo < 0 ? modulo + 4294967296.0 : modulo;
    return static_cast<unsigned long>(in_range);
}

void throw_index_size(Realm& realm, const std::string& why) {
    throw_dom(realm, "IndexSizeError", why);
}

/// A built-in from the realm's global object or, when there is no Window, its
/// global environment. Worker-safe DOM interfaces must not treat "global" and
/// "Window" as synonyms.
JsValue realm_global_binding(Realm& realm, const std::string& name) {
    if (realm.window.is_object()) return realm.window.get_property(name);
    if (auto scope = realm.global_scope.lock()) return scope->get(name);
    return JsValue();
}

/// The realm's `Uint8ClampedArray`, `length` bytes of zero.
JsValue clamped_array(Realm& realm, std::size_t length) {
    const JsValue array_ctor = realm_global_binding(realm, "Uint8ClampedArray");
    if (!array_ctor.is_function()) {
        js_throw_type_error("ImageData needs a realm with Uint8ClampedArray.");
    }
    // Constructed, not called: a typed-array constructor refuses a plain call
    // now (`Constructor Uint8ClampedArray requires 'new'`), and this is the
    // engine making the array for an ImageData, not a script. `js_call` here
    // reached the native through [[Call]] and threw.
    return js_construct(array_ctor, {JsValue::make_number(static_cast<double>(length))});
}

/// Writes `bytes` into `array`. Through the elements rather than through an
/// intermediate Array: a 16M-pixel image is 64 MB of bytes, and an Array of
/// them would be two gigabytes of JsValue before the typed array was even made.
void store_bytes(JsValue array, const std::vector<uint8_t>& bytes) {
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (bytes[i] == 0) continue;
        array.set_property(std::to_string(i), JsValue::make_number(bytes[i]));
    }
}

/// A new ImageData carrying `data` (its own, not a copy) and the size given.
JsValue image_data_with(Realm& realm, unsigned long width, unsigned long height, const JsValue& data,
                        const JsValue* derived, const std::string& color_space = "srgb") {
    auto state = std::make_shared<ImageDataState>();
    state->width = width;
    state->height = height;
    state->data = data;
    state->color_space = color_space;
    return realm.make("ImageData", state, derived);
}

/// A new ImageData of `width` x `height` transparent black pixels.
JsValue image_data_blank(Realm& realm, unsigned long width, unsigned long height, const JsValue* derived = nullptr,
                         const std::string& color_space = "srgb") {
    const std::size_t length = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    return image_data_with(realm, width, height, clamped_array(realm, length), derived, color_space);
}

/// A new ImageData of `width` x `height` holding `bytes`.
JsValue image_data_of_bytes(Realm& realm, unsigned long width, unsigned long height,
                            const std::vector<uint8_t>& bytes, const JsValue* derived,
                            const std::string& color_space) {
    JsValue array = clamped_array(realm, bytes.size());
    store_bytes(array, bytes);
    return image_data_with(realm, width, height, array, derived, color_space);
}


/// The `settings` argument's `colorSpace`, refused when it is not sRGB.
std::string color_space_of(const JsValue& settings) {
    if (settings.is_undefined() || settings.is_nullish()) return "srgb";
    const JsValue asked = member(settings, "colorSpace");
    if (asked.is_undefined()) return "srgb";
    const std::string name = to_str(asked);
    if (name != "srgb") {
        js_throw_type_error("ImageData: this engine stores its pixels in sRGB and cannot make the '" + name +
                            "' colour space the settings asked for.");
    }
    return "srgb";
}

/// `new ImageData(width, height)` or `new ImageData(data, sw[, sh])`.
JsValue construct_image_data(Realm& realm, const InterfaceDef&, Args args, const JsValue* derived) {
    if (args.empty() || js_arg(args, 0).is_undefined()) {
        js_throw_type_error("Failed to construct 'ImageData': 1 argument required, but only 0 present.");
    }
    const JsValue first = js_arg(args, 0);
    const JsValue array_ctor = realm_global_binding(realm, "Uint8ClampedArray");
    JsValue tag_of;
    if (array_ctor.is_function() && first.is_object_like()) {
        // `[object Uint8ClampedArray]` and nothing else: the internal slot the
        // interface is defined over, not a shape that looks like one.
        const JsValue object_ctor = realm_global_binding(realm, "Object");
        const JsValue prototype = object_ctor.get_property("prototype");
        tag_of = js_call(prototype.get_property("toString"), first, {});
    }
    if (array_ctor.is_function() && tag_of.type == JsType::String &&
        tag_of.to_string() == "[object Uint8ClampedArray]") {
        const double length_value = first.get_property("length").to_number();
        const unsigned long long length =
            std::isfinite(length_value) && length_value > 0 ? static_cast<unsigned long long>(length_value) : 0;
        if (length == 0 || length % 4 != 0) {
            throw_index_size(realm, "Failed to construct 'ImageData': the data must be a non-zero multiple of "
                                    "four bytes.");
        }
        const JsValue second = js_arg(args, 1);
        const JsValue third = js_arg(args, 2);
        unsigned long width = 0;
        unsigned long height = 0;
        if (second.is_undefined()) {
            throw_index_size(realm, "Failed to construct 'ImageData': the width of the data given was not "
                                    "provided.");
        }
        width = to_unsigned_long(second);
        if (width == 0 || static_cast<unsigned long long>(width) * 4ull > length) {
            throw_index_size(realm, "Failed to construct 'ImageData': the data is shorter than the width given.");
        }
        if (third.is_undefined()) {
            if (length % (static_cast<unsigned long long>(width) * 4ull) != 0) {
                throw_index_size(realm, "Failed to construct 'ImageData': the data is not a whole number of "
                                        "rows of the width given.");
            }
            height = static_cast<unsigned long>(length / (static_cast<unsigned long long>(width) * 4ull));
        } else {
            height = to_unsigned_long(third);
            if (height == 0 ||
                static_cast<unsigned long long>(width) * static_cast<unsigned long long>(height) * 4ull != length) {
                throw_index_size(realm, "Failed to construct 'ImageData': the data is not width times height "
                                        "pixels of four bytes.");
            }
        }
        const std::string color_space = color_space_of(js_arg(args, 3));
        return image_data_with(realm, width, height, first, derived, color_space);
    }
    if (first.is_object_like()) {
        // The overload that takes pixels was asked for, and the object given is
        // not the one it takes: WebIDL picks the overload by the argument's
        // shape and then refuses the value (HTML §4.12.5, the ImageData(data,
        // sw[, sh]) form).
        js_throw_type_error("Failed to construct 'ImageData': the data must be a Uint8ClampedArray.");
    }
    if (args.size() < 2) {
        js_throw_type_error("Failed to construct 'ImageData': 2 arguments required.");
    }
    const unsigned long width = to_unsigned_long(first);
    const unsigned long height = to_unsigned_long(js_arg(args, 1));
    if (width == 0 || height == 0) {
        throw_index_size(realm, "Failed to construct 'ImageData': the width and height must not be zero.");
    }
    if (static_cast<unsigned long long>(width) * static_cast<unsigned long long>(height) > kMaxImageDataPixels) {
        throw_index_size(realm, "Failed to construct 'ImageData': the area asked for is past the 16M pixel "
                                "ceiling this engine keeps.");
    }
    const std::string color_space = color_space_of(js_arg(args, 2));
    return image_data_blank(realm, width, height, derived, color_space);
}

// ---------------------------------------------------------------------------
// §4.12.5.1.7's `Path2D`
// ---------------------------------------------------------------------------

/// The script object's own state: the recorded calls. Held on the object as its
/// `JsExotic`, and mirrored into the value's payload by `construct_path2d` so the
/// four context methods can recognise a path argument in one `std::get_if`.
struct Path2DState : JsExotic {
    std::shared_ptr<Path2D> path = std::make_shared<Path2D>();
};

Path2DState& this_path2d() { return this_state<Path2DState>("Path2D"); }

/// The `(unrestricted double or DOMPointInit)` member used by `roundRect`.
/// Inner arrays retain this engine's `[x, y]` point spelling as well.
Point path_corner_radius(const JsValue& value) {
    Point radius;
    if (value.is_array()) {
        const auto& pair = value.array_elements();
        radius.x = pair.empty() ? 0.0f : static_cast<float>(to_double(pair[0]));
        radius.y = pair.size() < 2 ? 0.0f : static_cast<float>(to_double(pair[1]));
    } else if (value.is_object_like()) {
        const JsValue x = value.get_property("x");
        const JsValue y = value.get_property("y");
        radius.x = x.is_undefined() ? 0.0f : static_cast<float>(to_double(x));
        radius.y = y.is_undefined() ? 0.0f : static_cast<float>(to_double(y));
    } else {
        radius.x = radius.y = static_cast<float>(to_double(value));
    }
    if (radius.x < 0.0f || radius.y < 0.0f) {
        js_throw_range_error("Path2D.roundRect radius components must be non-negative");
    }
    return radius;
}

/// One recorded call, from an argument list. Written once and used by every
/// method so the offsets cannot drift between them.
bool op_from_args(const std::string& name, Args args, Path2D::Op& op) {
    const auto number = [&args](std::size_t i) { return static_cast<float>(to_double(args[i])); };
    const auto need = [&args](std::size_t n, const char* what) {
        require_args(args, n, what);
    };
    if (name == "moveTo") { need(2, "Path2D.moveTo"); op.kind = Path2D::Kind::MoveTo; op.a = number(0); op.b = number(1); return true; }
    if (name == "lineTo") { need(2, "Path2D.lineTo"); op.kind = Path2D::Kind::LineTo; op.a = number(0); op.b = number(1); return true; }
    if (name == "closePath") { op.kind = Path2D::Kind::ClosePath; return true; }
    if (name == "quadraticCurveTo") {
        need(4, "Path2D.quadraticCurveTo"); op.kind = Path2D::Kind::QuadraticCurveTo;
        op.a = number(0); op.b = number(1); op.c = number(2); op.d = number(3); return true;
    }
    if (name == "bezierCurveTo") {
        need(6, "Path2D.bezierCurveTo"); op.kind = Path2D::Kind::BezierCurveTo;
        op.a = number(0); op.b = number(1); op.c = number(2); op.d = number(3); op.e = number(4); op.f = number(5);
        return true;
    }
    if (name == "arcTo") {
        need(5, "Path2D.arcTo"); op.kind = Path2D::Kind::ArcTo;
        op.a = number(0); op.b = number(1); op.c = number(2); op.d = number(3); op.e = number(4); return true;
    }
    if (name == "arc") {
        need(5, "Path2D.arc"); op.kind = Path2D::Kind::Arc;
        op.a = number(0); op.b = number(1); op.c = number(2); op.d = number(3); op.e = number(4);
        op.clockwise = args.size() > 5 && args[5].is_truthy(); return true;
    }
    if (name == "ellipse") {
        need(7, "Path2D.ellipse"); op.kind = Path2D::Kind::Ellipse;
        op.a = number(0); op.b = number(1); op.c = number(2); op.d = number(3);
        op.e = number(4); op.f = number(5); op.g = number(6);
        op.clockwise = args.size() > 7 && args[7].is_truthy(); return true;
    }
    if (name == "rect") { need(4, "Path2D.rect"); op.kind = Path2D::Kind::Rect; op.a = number(0); op.b = number(1); op.c = number(2); op.d = number(3); return true; }
    if (name == "roundRect") {
        need(4, "Path2D.roundRect");
        op.a = number(0); op.b = number(1); op.c = number(2); op.d = number(3);
        // `radii` is one number or a sequence of up to four, each of which may be
        // itself a pair `[x, y]` for an elliptical corner. The context's binding
        // already reads that grammar for its own `roundRect`; this records the
        // same four corners so the replay goes through the same overload, and the
        // two cannot drift. A single number, or no argument, stays the one-radius
        // kind, which is what the context's own no-argument case does.
        if (args.size() <= 4 || args[4].is_nullish()) {
            op.kind = Path2D::Kind::RoundRect;
            op.e = 0.0f;
            return true;
        }
        std::vector<Point> corners;  // top-left, top-right, bottom-right, bottom-left
        const JsValue& radii = args[4];
        if (radii.is_array()) {
            const auto& a = radii.array_elements();
            if (a.empty() || a.size() > 4) {
                js_throw_range_error("Path2D.roundRect requires between one and four radii");
            }
            std::vector<Point> given;
            given.reserve(a.size());
            for (const JsValue& value : a) given.push_back(path_corner_radius(value));
            // CSS's clockwise spreading rule, now spreading both ellipse axes.
            if (given.size() == 1) corners = {given[0], given[0], given[0], given[0]};
            else if (given.size() == 2) corners = {given[0], given[1], given[0], given[1]};
            else if (given.size() == 3) corners = {given[0], given[1], given[2], given[1]};
            else corners = {given[0], given[1], given[2], given[3]};
        } else {
            const Point radius = path_corner_radius(radii);
            corners = {radius, radius, radius, radius};
        }
        const auto same = [](Point left, Point right) {
            return left.x == right.x && left.y == right.y;
        };
        // A circular radius common to all four keeps the compact one-radius kind.
        if (corners[0].x == corners[0].y && same(corners[0], corners[1]) &&
            same(corners[1], corners[2]) && same(corners[2], corners[3])) {
            op.kind = Path2D::Kind::RoundRect;
            op.e = corners[0].x;
            return true;
        }
        op.kind = Path2D::Kind::RoundRectRadii;
        for (int i = 0; i < 4; ++i) op.rr[i] = corners[static_cast<std::size_t>(i)];
        return true;
    }
    return false;
}

void install_path2d_methods(Realm& r, JsValue object, const std::shared_ptr<Path2D>& path) {
    for (const char* name : {"moveTo", "lineTo", "closePath", "quadraticCurveTo", "bezierCurveTo",
                             "arcTo", "arc", "ellipse", "rect", "roundRect"}) {
        const std::string which = name;
        const int length = (which == "closePath") ? 0 : (which == "rect" || which == "roundRect") ? 4
                          : (which == "quadraticCurveTo") ? 4 : (which == "bezierCurveTo") ? 6
                          : (which == "arcTo" || which == "arc") ? 5 : (which == "ellipse") ? 7 : 2;
        object.set_property(name, make_function(r, name, length,
            [path, which](Realm&, Args args) {
                Path2D::Op op;
                if (op_from_args(which, args, op)) path->add_op(std::move(op));
                return undefined();
            }));
    }
    // `addPath(path, transform)`: another `Path2D`, and optionally the matrix to
    // apply to its points. The path is kept by pointer, so adding the same path
    // twice adds its calls twice, which is what the specification says.
    object.set_property("addPath", make_function(r, "addPath", 1,
        [path](Realm&, Args args) {
            require_args(args, 1, "Path2D.addPath");
            auto other = args[0].path2d_value();
            if (!other) return undefined();
            Path2D::Op op;
            op.kind = Path2D::Kind::AddPath;
            op.path = other;
            if (args.size() >= 7) {
                op.transform = TransformMatrix2D{
                    static_cast<float>(to_double(args[1])), static_cast<float>(to_double(args[2])),
                    static_cast<float>(to_double(args[3])), static_cast<float>(to_double(args[4])),
                    static_cast<float>(to_double(args[5])), static_cast<float>(to_double(args[6]))};
            }
            path->add_op(std::move(op));
            return undefined();
        }));
}

JsValue construct_path2d(Realm& r, const InterfaceDef&, Args args, const JsValue* derived) {
    // Three forms in §4.12.5.1.7: `new Path2D()`, `new Path2D(svgPathString)` and
    // `new Path2D(otherPath)`, which copies the other path's recorded calls at
    // the moment of the copy.
    auto state = std::make_shared<Path2DState>();
    if (!args.empty() && !args[0].is_undefined()) {
        if (auto other = args[0].path2d_value()) {
            state->path = std::make_shared<Path2D>(*other);
        } else if (args[0].type == JsType::String) {
            // SVG path data. `build_svg_path` in SvgRenderer walks the grammar into
            // a sink, so the string is recorded as the equivalent calls and is
            // replayed into a context the same way a hand-built path is.
            state->path = parse_svg_path_data(args[0].to_string());
            if (!state->path) js_throw_type_error("Path2D: the path data could not be parsed");
        } else {
            js_throw_type_error("Path2D: the argument must be path data or a Path2D");
        }
    }
    // The value the page holds carries the path in its payload as well as in the
    // exotic state, so `ctx.fill(p)` recognises it with one `std::get_if`.
    JsValue value = r.make("Path2D", state, derived);
    value.set_path2d_value(state->path);
    install_path2d_methods(r, value, state->path);
    return value;
}

void setup_path2d(Iface&) {}

void setup_image_data(Iface& I) {
    I.getter("width", [](Realm&) { return num(static_cast<double>(this_image_data().width)); });
    I.getter("height", [](Realm&) { return num(static_cast<double>(this_image_data().height)); });
    I.getter("data", [](Realm&) { return this_image_data().data; });
    I.getter("colorSpace", [](Realm&) { return str(this_image_data().color_space); });
}

// ---------------------------------------------------------------------------
// The three canvas methods that speak ImageData
// ---------------------------------------------------------------------------

/// The size an ImageData must have, from the arguments given.
void require_size(Realm& realm, unsigned long width, unsigned long height, const char* what) {
    if (width == 0 || height == 0) {
        throw_index_size(realm, std::string(what) + ": the width and height must not be zero.");
    }
    if (static_cast<unsigned long long>(width) * static_cast<unsigned long long>(height) > kMaxImageDataPixels) {
        throw_index_size(realm, std::string(what) +
                                    ": the area asked for is past the 16M pixel ceiling this engine keeps.");
    }
}

/// `createImageData`, `getImageData` and `putImageData` on a fresh 2D context.
/// They are here, and not beside the rest of the context in Canvas2D.cpp,
/// because an ImageData's `data` is a `Uint8ClampedArray`, which only a realm
/// can make.
void install_image_data_methods(Realm& r, JsValue context_object,
                                const std::shared_ptr<CanvasRenderingContext2D>& context) {
    auto get_ctx = [context]() -> CanvasRenderingContext2D* { return context.get(); };

    context_object.set_property("createImageData", make_function(r, "createImageData", 1, [](Realm& realm, Args args) {
        if (const ImageDataState* source = image_data_of(js_arg(args, 0))) {
            // The same size, and never the same pixels: transparent black.
            return image_data_blank(realm, source->width, source->height);
        }
        const unsigned long width = to_unsigned_long(js_arg(args, 0));
        const unsigned long height = to_unsigned_long(js_arg(args, 1));
        require_size(realm, width, height, "Failed to execute 'createImageData' on 'CanvasRenderingContext2D'");
        return image_data_blank(realm, width, height);
    }));

    context_object.set_property("getImageData", make_function(r, "getImageData", 4, [get_ctx](Realm& realm, Args args) {
        require_args(args, 4, "CanvasRenderingContext2D.getImageData");
        long sx = to_long(args[0]);
        long sy = to_long(args[1]);
        long sw = to_long(args[2]);
        long sh = to_long(args[3]);
        if (sw == 0 || sh == 0) {
            throw_index_size(realm, "Failed to execute 'getImageData' on 'CanvasRenderingContext2D': the width "
                                    "and height must not be zero.");
        }
        if (sw < 0) { sx += sw; sw = -sw; }
        if (sh < 0) { sy += sh; sh = -sh; }
        if (static_cast<unsigned long long>(sw) * static_cast<unsigned long long>(sh) > kMaxImageDataPixels) {
            throw_index_size(realm, "Failed to execute 'getImageData' on 'CanvasRenderingContext2D': the area "
                                    "asked for is past the 16M pixel ceiling this engine keeps.");
        }
        const std::vector<uint8_t> rgba = get_ctx()->get_image_data_rgba(
            static_cast<int>(std::clamp(sx, -2147483647l, 2147483647l)),
            static_cast<int>(std::clamp(sy, -2147483647l, 2147483647l)),
            static_cast<int>(std::clamp(sw, 0l, 2147483647l)),
            static_cast<int>(std::clamp(sh, 0l, 2147483647l)));
        return image_data_of_bytes(realm, static_cast<unsigned long>(sw), static_cast<unsigned long>(sh), rgba,
                                   nullptr, "srgb");
    }));

    context_object.set_property("putImageData", make_function(r, "putImageData", 3, [get_ctx](Realm&, Args args) {
        require_args(args, 3, "CanvasRenderingContext2D.putImageData");
        const ImageDataState* source = image_data_of(args[0]);
        if (!source) {
            js_throw_type_error("Failed to execute 'putImageData' on 'CanvasRenderingContext2D': the value "
                                "provided is not of type 'ImageData'.");
        }
        const long dx = to_long(args[1]);
        const long dy = to_long(args[2]);
        // The dirty rectangle, and the whole image when none is given.
        long dirty_x = 0;
        long dirty_y = 0;
        long dirty_width = static_cast<long>(source->width);
        long dirty_height = static_cast<long>(source->height);
        if (args.size() > 3) dirty_x = to_long(args[3]);
        if (args.size() > 4) dirty_y = to_long(args[4]);
        if (args.size() > 5) dirty_width = to_long(args[5]);
        if (args.size() > 6) dirty_height = to_long(args[6]);
        if (dirty_width < 0) { dirty_x += dirty_width; dirty_width = -dirty_width; }
        if (dirty_height < 0) { dirty_y += dirty_height; dirty_height = -dirty_height; }
        // Clip it to the image: what is outside has no pixels to write.
        const long left = std::max(dirty_x, 0l);
        const long top = std::max(dirty_y, 0l);
        const long right = std::min(dirty_x + dirty_width, static_cast<long>(source->width));
        const long bottom = std::min(dirty_y + dirty_height, static_cast<long>(source->height));
        if (right <= left || bottom <= top) return undefined();

        const long width = right - left;
        const long height = bottom - top;
        const std::size_t image_width = source->width;
        std::vector<uint8_t> bytes(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u, 0);
        const JsValue& data = source->data;
        for (long y = 0; y < height; ++y) {
            for (long x = 0; x < width; ++x) {
                const std::size_t source_index =
                    (static_cast<std::size_t>(top + y) * image_width + static_cast<std::size_t>(left + x)) * 4u;
                const double values[4] = {
                    data.get_property(std::to_string(source_index + 0)).to_number(),
                    data.get_property(std::to_string(source_index + 1)).to_number(),
                    data.get_property(std::to_string(source_index + 2)).to_number(),
                    data.get_property(std::to_string(source_index + 3)).to_number(),
                };
                const std::size_t target = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                                            static_cast<std::size_t>(x)) * 4u;
                for (int channel = 0; channel < 4; ++channel) {
                    const long rounded = std::isfinite(values[channel]) ? std::lround(values[channel]) : 0;
                    bytes[target + static_cast<std::size_t>(channel)] =
                        static_cast<uint8_t>(std::clamp(rounded, 0l, 255l));
                }
            }
        }
        // The transform, the clip and globalAlpha are not consulted: this is a
        // write of pixels, not a drawing operation.
        get_ctx()->put_image_data_rgba(bytes.data(), static_cast<int>(width), static_cast<int>(height),
                                       static_cast<int>(std::clamp(dx + left, -2147483647l, 2147483647l)),
                                       static_cast<int>(std::clamp(dy + top, -2147483647l, 2147483647l)));
        return undefined();
    }));
}

// Defined below, beside toDataURL(): both need the same answer to "what
// bitmap does this canvas have", including for a canvas that never had a
// context.
std::shared_ptr<ImageData> canvas_bitmap_for_serialization(Element& el);

// --- CanvasRenderingContext2D.drawImage() ----------------------------------
//
// HTML §4.12.5.1 and the 2D context's drawing model: `drawImage(image, dx, dy)`
// and its three- and five-argument forms, where the source is an
// `HTMLCanvasElement`, an `ImageBitmap`, or an `HTMLImageElement` whose
// bitmap the layout pass has already decoded.
//
// The origin-clean flag is what this method is *for*. Drawing a source that is
// not known to be CORS-same-origin makes the destination canvas's bitmap
// unclean, and `toDataURL()` then refuses it. The flag is only ever cleared
// here, and only ever set by a resize, which replaces the bitmap.
//
// What this engine can read decides what it can be asked. A canvas and an
// ImageBitmap have pixels it holds; an `<img>` has pixels from the loader —
// which fetches and decodes on demand, so a page that draws before any layout
// pass still gets its picture. The loader records whether the fetch was
// cross-origin (ResourceResponse::cross_origin) — a cross-origin `<img>`
// without `crossorigin` therefore taints.
//
// §4.12.5.1 separates a wrong *kind* of argument from an unusable *source*, and
// the binding must too. A value that is no image source at all — a string, a
// number — is a `TypeError`. A source that is the right kind but has no bitmap
// to give — an `<img>` with no `src`, one whose fetch failed, one whose bytes
// do not decode, an `ImageBitmap` that `close()` detached — is step 2's
// "return, without drawing anything": no exception, no taint, no pixel moved.
// Throwing there made a page's fallback path (draw, and if it throws, skip)
// see a programming error where the standard says there is merely nothing yet.

namespace {

/// The pixels a drawImage source holds, and whether they are known to be
/// CORS-same-origin. False when the source is not something this engine can
/// read at all.
struct DrawSource {
    std::shared_ptr<ImageData> pixels;
    bool origin_clean{true};
};

/// Whether `value` names an image source, and if so whether the source has a
/// bitmap to draw. `NotASource` is the thrown case; `Unusable` is the silent
/// one.
enum class DrawSourceKind { NotASource, Unusable, Ready };

DrawSourceKind draw_source_from(const JsValue& value, DrawSource& out) {
    // A canvas: its bitmap is the context's, and a canvas that never had a
    // context still has a blank bitmap of its size.
    if (std::shared_ptr<Element> el = element_of(value); el && el->tag_name() == "canvas") {
        if (auto ctx = el->canvas_context()) {
            if (ctx->has_backing_store()) {
                out.pixels = ctx->image_data();
                out.origin_clean = ctx->origin_clean();
                return out.pixels ? DrawSourceKind::Ready : DrawSourceKind::NotASource;
            }
            return DrawSourceKind::NotASource;
        }
        out.pixels = canvas_bitmap_for_serialization(*el);
        // A fresh blank bitmap of the element's size is clean: no pixel in it
        // came from anywhere.
        out.origin_clean = true;
        return out.pixels ? DrawSourceKind::Ready : DrawSourceKind::NotASource;
    }
    // An ImageBitmap: the pixels are the state's, and the state carries
    // whether the bitmap was made from something origin-clean. A closed one
    // is [[Detached]] — the standard's "return, without drawing anything",
    // not a thrown error.
    if (ImageBitmapState* bm = state_of<ImageBitmapState>(value)) {
        if (bm->closed) return DrawSourceKind::Unusable;
        auto image = std::make_shared<ImageData>();
        image->width = bm->width;
        image->height = bm->height;
        image->pixels = bm->pixels;
        out.pixels = std::move(image);
        out.origin_clean = bm->origin_clean;
        return out.pixels->is_valid() ? DrawSourceKind::Ready : DrawSourceKind::NotASource;
    }
    // An `<img>`: whatever the loader has decoded for it — fetched on demand
    // when nothing has, so a draw before layout works. A source that is an
    // image element and yet has no pixels (no `src`, a fetch that failed,
    // bytes that do not decode) is an unusable source, not a wrong argument.
    // `decoded_cross_origin` records a fetch that was not CORS-same-origin.
    if (std::shared_ptr<Element> el = element_of(value); el && el->tag_name() == "img") {
        std::shared_ptr<ImageData> decoded = load_image_for_element(*el);
        if (!decoded || !decoded->is_valid()) return DrawSourceKind::Unusable;
        out.pixels = std::move(decoded);
        out.origin_clean = !el->image_source_cross_origin();
        return DrawSourceKind::Ready;
    }
    return DrawSourceKind::NotASource;
}

} // namespace

void install_draw_image(Realm& r, JsValue context_object,
                        const std::shared_ptr<CanvasRenderingContext2D>& context) {
    auto get_ctx = [context]() -> CanvasRenderingContext2D* { return context.get(); };

    context_object.set_property("drawImage", make_function(r, "drawImage", 3, [get_ctx](Realm& realm, Args args) {
        require_args(args, 3, "CanvasRenderingContext2D.drawImage");
        const std::size_t n = args.size();
        if (n != 3 && n != 5 && n < 9) {
            js_throw_type_error(
                "Failed to execute 'drawImage' on 'CanvasRenderingContext2D': Overload resolution failed.");
        }
        DrawSource source;
        const DrawSourceKind kind = draw_source_from(args[0], source);
        if (kind == DrawSourceKind::NotASource) {
            js_throw_type_error(
                "Failed to execute 'drawImage' on 'CanvasRenderingContext2D': the provided value is not "
                "an image source this engine can read.");
        }

        // 3, 5 and 9 argument forms. Numeric arguments convert in Web IDL
        // order before the §4.12.5.1 usability return.
        double sx = 0, sy = 0, sw = 0, sh = 0;
        double dx = 0, dy = 0, dw = 0, dh = 0;
        if (n == 3) {
            dx = to_double(args[1]);
            dy = to_double(args[2]);
        } else if (n == 5) {
            dx = to_double(args[1]);
            dy = to_double(args[2]);
            dw = to_double(args[3]);
            dh = to_double(args[4]);
        } else {
            sx = to_double(args[1]);
            sy = to_double(args[2]);
            sw = to_double(args[3]);
            sh = to_double(args[4]);
            dx = to_double(args[5]);
            dy = to_double(args[6]);
            dw = to_double(args[7]);
            dh = to_double(args[8]);
        }
        if (kind == DrawSourceKind::Unusable) {
            // §4.12.5.1: a fetch that failed, bytes that do not decode, an
            // element with no `src` or in a windowless document, a closed
            // bitmap — the call returns without drawing anything, and without
            // the origin-clean step, because no pixels were drawn.
            return undefined();
        }
        // §4.12.5.1 step: a source that is not origin-clean clears the flag.
        if (!source.origin_clean) get_ctx()->set_origin_clean(false);

        if (n >= 9) {
            // Source rectangle, cropped out of the pixels before drawing.
            const int ix = static_cast<int>(std::lround(sx));
            const int iy = static_cast<int>(std::lround(sy));
            const int iw = static_cast<int>(std::lround(sw));
            const int ih = static_cast<int>(std::lround(sh));
            if (iw <= 0 || ih <= 0) return undefined();
            auto cropped = std::make_shared<ImageData>();
            cropped->width = iw;
            cropped->height = ih;
            cropped->pixels.assign(static_cast<std::size_t>(iw) * static_cast<std::size_t>(ih), 0);
            for (int y = 0; y < ih; ++y) {
                for (int x = 0; x < iw; ++x) {
                    cropped->pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(iw) +
                                    static_cast<std::size_t>(x)] = source.pixels->get_pixel(ix + x, iy + y);
                }
            }
            source.pixels = std::move(cropped);
        }
        get_ctx()->draw_image(source.pixels, static_cast<float>(dx), static_cast<float>(dy),
                              static_cast<float>(dw), static_cast<float>(dh));
        (void)realm;
        return undefined();
    }));
}

// --- HTMLCanvasElement.toDataURL() -----------------------------------------
//
// HTML §4.12.5.4, "serializing the bitmap": this engine has a PNG
// encoder only. Every requested type without an encoder falls back to PNG;
// an invalid or unsupported MIME type is not itself an encoding failure.
// A canvas that is not origin-clean still refuses to expose its pixels.

/// The bitmap to serialize. A canvas that has never had a context still has
/// one — the standard's canvas bitmap exists from the element — so this builds
/// a blank one of the element's size rather than creating a context: a page
/// that never asked for `2d` does not get one by asking for a data URL.
std::shared_ptr<ImageData> canvas_bitmap_for_serialization(Element& el) {
    if (auto context = el.canvas_context()) {
        const std::shared_ptr<ImageData> image = context->image_data();
        // Over the raster budget the backing store is a single pixel that
        // drawing does nothing to (RasterBudget.hpp): there is no image here
        // to serialize, and `data:,` is the honest answer.
        if (!image || image->width != context->width() || image->height != context->height()) return nullptr;
        return image;
    }

    unsigned long width = 300;
    unsigned long height = 150;
    if (const std::string* text = el.attribute("width")) {
        if (!parse_html_non_negative_integer(*text, width)) width = 300;
    }
    if (const std::string* text = el.attribute("height")) {
        if (!parse_html_non_negative_integer(*text, height)) height = 150;
    }
    if (width == 0 || height == 0) return nullptr;
    if (!RasterBudget::allows(static_cast<std::int64_t>(width), static_cast<std::int64_t>(height))) return nullptr;

    auto blank = std::make_shared<ImageData>();
    blank->width = static_cast<int>(width);
    blank->height = static_cast<int>(height);
    blank->pixels.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
    return blank;
}

JsValue canvas_to_data_url(Element& el, Args args) {
    // Convert even though every type selects PNG: conversion can run script
    // and throw, as required by the IDL argument conversion.
    if (!args.empty() && !args[0].is_undefined()) (void)to_str(args[0]);

    // HTML §4.12.5.1 and §4.12.5.4: a bitmap that is not origin-clean must not
    // be handed back, whatever type was asked for — the check comes before the
    // type is looked at, because the pixels are what is protected, not the
    // encoding. This is the whole point of the flag: it is the only thing
    // standing between a page and a cross-origin image it drew.
    if (auto context = el.canvas_context(); context && !context->origin_clean()) {
        throw_dom(current_realm(), "SecurityError",
                  "Failed to execute 'toDataURL' on 'HTMLCanvasElement': the canvas has been tainted by "
                  "cross-origin data.");
    }

    const std::shared_ptr<ImageData> bitmap = canvas_bitmap_for_serialization(el);
    if (!bitmap || !bitmap->is_valid()) return str("data:,");

    std::vector<uint8_t> png;
    if (!ImageDecoder::encode_png(*bitmap, png)) return str("data:,");
    return str("data:image/png;base64," + base64_encode(png.data(), png.size()));
}

/// Serialize as PNG, asynchronously delivering the Blob or null for an
/// invalid bitmap or a genuine encoding failure. Unsupported types fall back
/// to PNG; the quality argument does not affect this lossless encoder.
JsValue canvas_to_blob(Realm& r, Element& el, Args args) {
    require_args(args, 1, "HTMLCanvasElement.toBlob");
    const JsValue callback = js_arg(args, 0);
    if (!callback.is_callable()) {
        js_throw_type_error(
            "Failed to execute 'toBlob' on 'HTMLCanvasElement': parameter 1 is not of type 'Function'.");
    }
    // Preserve IDL string conversion and its observable side effects.
    if (args.size() > 1 && !args[1].is_undefined()) (void)to_str(args[1]);

    // §4.12.5.1 and §4.12.5.4: an unclean bitmap is not handed back,
    // whatever type was asked for. The check comes before the type is looked
    // at, because the pixels are what is protected, not the encoding — the
    // same rule `toDataURL()` enforces, and the reason this method is part
    // of the origin-clean flag's contract rather than an inconvenience.
    if (auto context = el.canvas_context(); context && !context->origin_clean()) {
        throw_dom(r, "SecurityError",
                  "Failed to execute 'toBlob' on 'HTMLCanvasElement': the canvas has been tainted by "
                  "cross-origin data.");
    }

    std::string bytes;
    if (const std::shared_ptr<ImageData> bitmap = canvas_bitmap_for_serialization(el);
        bitmap && bitmap->is_valid()) {
        std::vector<uint8_t> png;
        if (ImageDecoder::encode_png(*bitmap, png)) {
            bytes.assign(reinterpret_cast<const char*>(png.data()), png.size());
        }
    }
    const bool produced = !bytes.empty();
    // The callback runs in its own task, with the blob (or null when the
    // encoding failed): a script that did not expect a synchronous call and
    // a script that did both see the standard's shape.
    Realm* realm = &r;
    EventLoop::default_loop().post_task(
        [realm, callback, bytes = std::move(bytes), produced]() {
            if (!realm->alive) return;
            JsValue argument = produced ? make_blob(*realm, bytes, "image/png") : null();
            js_call(callback, JsValue(), {argument});
        },
        {js_roots({callback})});
    return undefined();
}

// A pattern is intrinsically nonserializable even after its own properties
// or prototype are changed. Its raster payload stays in JsValue, not in an
// opaque closure which could retain the original pattern or its canvas.
struct CanvasPatternState : JsExotic {};

void setup_canvas_pattern(Iface& I) {
    I.method("setTransform", 0, [](Realm&, Args args) {
        auto pattern = JsValue::current_this().canvas_pattern_value();
        if (!pattern) throw_illegal_invocation("CanvasPattern");
        const JsValue init = args.empty() ? undefined() : args[0];
        if (!init.is_nullish() && !init.is_object_like())
            js_throw_type_error("CanvasPattern.setTransform: parameter 1 is not a dictionary.");
        // WebIDL dictionary conversion reads and converts each member in
        // lexicographic order, including aliases, before the geometry fixup.
        static constexpr const char* names[] = {
            "a", "b", "c", "d", "e", "f", "m11", "m12", "m21", "m22", "m41", "m42"};
        std::array<double, 12> values{};
        std::array<bool, 12> present{};
        if (!init.is_nullish()) {
            for (size_t i = 0; i < values.size(); ++i) {
                JsValue value = init.get_property(names[i]);
                if (!value.is_undefined()) {
                    present[i] = true;
                    values[i] = to_double(value);
                }
            }
        }
        for (size_t i = 0; i < 6; ++i) {
            if (present[i] && present[i + 6] && values[i] != values[i + 6] &&
                !(std::isnan(values[i]) && std::isnan(values[i + 6])))
                js_throw_type_error("CanvasPattern.setTransform: conflicting matrix aliases.");
            if (!present[i]) values[i] = present[i + 6] ? values[i + 6] : (i == 0 || i == 3 ? 1 : 0);
        }
        // DOMMatrix2DInit has unrestricted doubles. Saturate at the renderer's
        // float boundary (including infinities), rather than making infinity a
        // no-op or introducing infinite coefficients through a narrowing cast.
        // At this graphics-scalar boundary NaN becomes zero, as in the
        // browser's saturated scalar conversion; alias validation above still
        // compares the unrestricted values before this narrowing.
        auto scalar = [](double value) {
            if (std::isnan(value)) return 0.0f;
            const double limit = std::numeric_limits<float>::max();
            return static_cast<float>(std::clamp(value, -limit, limit));
        };
        pattern->transform = TransformMatrix2D{
            scalar(values[0]), scalar(values[1]), scalar(values[2]),
            scalar(values[3]), scalar(values[4]), scalar(values[5])};
        return undefined();
    });
}

/// Removes an **own data property** from `object`, so that a live read falls
/// through to `JsValue::get_property`'s canvas fast-path. `clear_slot` is not
/// this: it erases the hidden `%name` slot, and the property the context object
/// shadows the fast-path with is an ordinary one called `name`.
void drop_own(JsValue& object, const std::string& name) {
    if (JsObject* cell = object.property_cell()) cell->properties.erase(name);
}

// HTML's four readback values live in internal slots. The native drawing
// state remains authoritative; this type also supplies the alpha-preserving
// colour serialization used by the separate offscreen binding.
struct HtmlPaintMirrors {
    static constexpr std::array<const char*, 4> names = {
        "fillStyle", "strokeStyle", "lineWidth", "globalCompositeOperation"};

    static JsValue colour(Color c) {
        if (c.a == 255) return str(c.to_hex());
        CssColor css = CssColor::from_srgb8(c);
        css.from_8bit_alpha = true;
        return str(css.serialize_computed());
    }
};

void sync_html_canvas_mirrors(const JsValue& receiver, const CanvasRenderingContext2D& c) {
    for (size_t i = 0; i < HtmlPaintMirrors::names.size(); ++i) {
        const char* name = HtmlPaintMirrors::names[i];
        if (i < 2) {
            const JsValue& paint = i == 0 ? c.fill_paint : c.stroke_paint;
            set_slot(receiver, html_canvas_mirror_slot(name), paint.is_undefined()
                ? HtmlPaintMirrors::colour(i == 0 ? c.fill_style : c.stroke_style) : paint);
        } else if (i == 2) {
            set_slot(receiver, html_canvas_mirror_slot(name), num(c.line_width));
        } else {
            set_slot(receiver, html_canvas_mirror_slot(name), str(c.global_composite_operation));
        }
    }
}

JsValue html_canvas_state_get(const JsValue& receiver, const CanvasRenderingContext2D& c,
                              const std::string& name) {
    if (name == "fillStyle" || name == "strokeStyle") {
        const bool fill = name == "fillStyle";
        const JsValue& paint = fill ? c.fill_paint : c.stroke_paint;
        if (!paint.is_undefined()) return paint;
        if (const JsValue* stored = slot(receiver, html_canvas_mirror_slot(name))) return *stored;
        return HtmlPaintMirrors::colour(fill ? c.fill_style : c.stroke_style);
    }
    if (name == "lineWidth") return num(c.line_width);
    if (name == "globalCompositeOperation") return str(c.global_composite_operation);
    return undefined();
}

void initialize_html_canvas_mirrors(const JsValue& receiver, const CanvasRenderingContext2D& c) {
    sync_html_canvas_mirrors(receiver, c);
}

void reset_html_canvas_mirrors(const JsValue& receiver, const CanvasRenderingContext2D& c) {
    sync_html_canvas_mirrors(receiver, c);
}

/// §4.12.5.1's `reset()`, bound here rather than in `Canvas2D.cpp` because
/// four of the properties it resets were copied onto **this object** by
/// `CanvasRenderingContext2D::to_js_value` — `fillStyle`, `strokeStyle`,
/// `lineWidth` and `globalCompositeOperation` are own data properties, and an
/// own property shadows the live read in `JsValue::get_property`. The
/// renderer's `reset()` puts its fields back and this writes the same four
/// back to the object, so that the object and the renderer agree afterwards.
/// Without the second half the context keeps answering with the colour it had
/// before the reset, which is what a test that only checks `.lineWidth` catches
/// and one that only checks that `reset` exists does not.
/// Writes the four own data properties mirrored onto a 2D context JS object
/// back to their reset values so they cannot shadow the renderer's default
/// state after `reset()` or after resizing the canvas via `width`/`height`.
void sync_canvas_2d_reset_properties(JsValue& object, const CanvasRenderingContext2D& c) {
    // A reset leaves colours, never gradient/pattern paints; drop any shadowed
    // own slots first so reads cannot observe stale objects.
    drop_own(object, "fillStyle");
    drop_own(object, "strokeStyle");
    drop_own(object, "lineWidth");
    drop_own(object, "globalCompositeOperation");
    object.set_property("fillStyle", JsValue::make_string(c.fill_style.to_hex()));
    object.set_property("strokeStyle", JsValue::make_string(c.stroke_style.to_hex()));
    object.set_property("lineWidth", JsValue::make_number(c.line_width));
    object.set_property("globalCompositeOperation",
                        JsValue::make_string(c.global_composite_operation));
}

// Offscreen contexts used to expose the renderer's bare save/restore methods.
// Keep their JS mirror stack alongside the native stack, rather than calling
// setters after restore: a setter would mutate the paint just restored (and
// to_hex() would turn a translucent colour opaque). Explicit author-defined
// own properties are shadows, not engine mirrors, and must survive restore.
struct OffscreenPaintMirrors : JsExotic {
    static constexpr std::array<const char*, 4> names = {
        "fillStyle", "strokeStyle", "lineWidth", "globalCompositeOperation"};
    std::array<bool, 4> author_defined{};
    std::vector<std::array<JsValue, 4>> saved;

    Definition defining(JsObject*, const std::string& name, const PropertyDefinition&) override {
        for (size_t i = 0; i < names.size(); ++i)
            if (name == names[i]) author_defined[i] = true;
        return Definition::NotMine;
    }
    bool is_author_defined_property(JsObject* self, const std::string& name) const override {
        if (!self || !self->properties.count(name)) return false;
        for (size_t i = 0; i < names.size(); ++i)
            if (name == names[i]) return author_defined[i];
        return false;
    }
    SetResult set(JsObject* self, const std::string& name, const JsValue&) override {
        // A deleted shadow followed by assignment is an engine mirror again.
        if (!self->properties.count(name)) {
            for (size_t i = 0; i < names.size(); ++i)
                if (name == names[i]) author_defined[i] = false;
        }
        return SetResult::NotHandled;
    }
    void trace(Heap& heap) override {
        for (const auto& frame : saved)
            for (const auto& value : frame) heap.mark_value(value);
    }
};

// The offscreen paint mirrors' per-context state, made with the context.
// Their stack is driven by the prototype save/restore in
// setup_canvas_2d_context, which read it off the receiver; the methods
// themselves are no longer installed per context (Phase 1526).
void initialize_offscreen_paint_mirrors(JsValue object) {
    object.property_cell()->exotic = std::make_shared<OffscreenPaintMirrors>();
}

// --- WebGL 1.0 / 2.0 WebIDL bindings (Khronos WebGL 1.0 §5 / 2.0 §3) --------

struct WebGLHandleState : JsExotic {
    std::weak_ptr<WebGLContext> ctx;
    uint32_t id = 0;
};

struct WebGLUniformLocationState : JsExotic {
    std::weak_ptr<WebGLContext> ctx;
    uint32_t program_id = 0;
    int location = -1;
};

struct WebGLActiveInfoState : JsExotic {
    WebGLActiveVar info;
};

struct WebGLPrecisionFormatState : JsExotic {
    int range_min = 127;
    int range_max = 127;
    int precision = 23;
};

struct WebGLContextState : JsExotic {
    std::shared_ptr<WebGLContext> ctx;
};

std::string normalize_canvas_context_type(const std::string& raw) {
    const std::string t = ascii_lower(raw);
    if (t == "experimental-webgl") return "webgl";
    if (t == "2d" || t == "webgl" || t == "webgl2") return t;
    return "";
}

JsValue make_webgl_handle(Realm& r, const char* iface, const std::shared_ptr<WebGLContext>& ctx, uint32_t id) {
    if (id == 0) return null();
    auto st = std::make_shared<WebGLHandleState>();
    st->ctx = ctx;
    st->id = id;
    return r.make(iface, st);
}

uint32_t webgl_handle_id(const JsValue& v, const std::shared_ptr<WebGLContext>& ctx) {
    if (v.is_nullish()) return 0;
    if (auto* st = state_of<WebGLHandleState>(v)) {
        if (st->ctx.lock() == ctx) return st->id;
    }
    return 0;
}

WebGLContext& this_webgl_context() {
    auto* st = state_of<WebGLContextState>(JsValue::current_this());
    if (!st || !st->ctx) {
        js_throw_type_error("Illegal invocation on WebGLRenderingContext");
    }
    return *st->ctx;
}

std::shared_ptr<WebGLContext> this_webgl_context_ptr() {
    auto* st = state_of<WebGLContextState>(JsValue::current_this());
    if (!st || !st->ctx) {
        js_throw_type_error("Illegal invocation on WebGLRenderingContext");
    }
    return st->ctx;
}

std::vector<float> webgl_read_float_array(const JsValue& v, std::size_t max_elems = 64) {
    std::vector<float> out;
    if (v.is_nullish()) return out;
    const std::size_t len = static_cast<std::size_t>(std::max(0.0, to_double(v.get_property("length"))));
    const std::size_t n = std::min(len, max_elems);
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(static_cast<float>(to_double(v.get_property(std::to_string(i)))));
    }
    return out;
}

std::vector<int> webgl_read_int_array(const JsValue& v, std::size_t max_elems = 64) {
    std::vector<int> out;
    if (v.is_nullish()) return out;
    const std::size_t len = static_cast<std::size_t>(std::max(0.0, to_double(v.get_property("length"))));
    const std::size_t n = std::min(len, max_elems);
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(static_cast<int>(to_double(v.get_property(std::to_string(i)))));
    }
    return out;
}

void setup_webgl_active_info(Iface& I) {
    I.getter("name", [](Realm&) { return str(this_state<WebGLActiveInfoState>("WebGLActiveInfo").info.name); });
    I.getter("size", [](Realm&) { return num(static_cast<double>(this_state<WebGLActiveInfoState>("WebGLActiveInfo").info.size)); });
    I.getter("type", [](Realm&) { return num(static_cast<double>(this_state<WebGLActiveInfoState>("WebGLActiveInfo").info.type)); });
}

void setup_webgl_precision_format(Iface& I) {
    I.getter("rangeMin", [](Realm&) { return num(static_cast<double>(this_state<WebGLPrecisionFormatState>("WebGLShaderPrecisionFormat").range_min)); });
    I.getter("rangeMax", [](Realm&) { return num(static_cast<double>(this_state<WebGLPrecisionFormatState>("WebGLShaderPrecisionFormat").range_max)); });
    I.getter("precision", [](Realm&) { return num(static_cast<double>(this_state<WebGLPrecisionFormatState>("WebGLShaderPrecisionFormat").precision)); });
}

void install_webgl_constants(Iface& I, bool webgl2) {
    using namespace litebird::webgl;
    I.constant("DEPTH_BUFFER_BIT", DEPTH_BUFFER_BIT);
    I.constant("STENCIL_BUFFER_BIT", STENCIL_BUFFER_BIT);
    I.constant("COLOR_BUFFER_BIT", COLOR_BUFFER_BIT);
    I.constant("POINTS", POINTS);
    I.constant("LINES", LINES);
    I.constant("LINE_LOOP", LINE_LOOP);
    I.constant("LINE_STRIP", LINE_STRIP);
    I.constant("TRIANGLES", TRIANGLES);
    I.constant("TRIANGLE_STRIP", TRIANGLE_STRIP);
    I.constant("TRIANGLE_FAN", TRIANGLE_FAN);
    I.constant("ZERO", ZERO);
    I.constant("ONE", ONE);
    I.constant("SRC_COLOR", SRC_COLOR);
    I.constant("ONE_MINUS_SRC_COLOR", ONE_MINUS_SRC_COLOR);
    I.constant("SRC_ALPHA", SRC_ALPHA);
    I.constant("ONE_MINUS_SRC_ALPHA", ONE_MINUS_SRC_ALPHA);
    I.constant("DST_ALPHA", DST_ALPHA);
    I.constant("ONE_MINUS_DST_ALPHA", ONE_MINUS_DST_ALPHA);
    I.constant("DST_COLOR", DST_COLOR);
    I.constant("ONE_MINUS_DST_COLOR", ONE_MINUS_DST_COLOR);
    I.constant("SRC_ALPHA_SATURATE", SRC_ALPHA_SATURATE);
    I.constant("CONSTANT_COLOR", CONSTANT_COLOR);
    I.constant("ONE_MINUS_CONSTANT_COLOR", ONE_MINUS_CONSTANT_COLOR);
    I.constant("CONSTANT_ALPHA", CONSTANT_ALPHA);
    I.constant("ONE_MINUS_CONSTANT_ALPHA", ONE_MINUS_CONSTANT_ALPHA);
    I.constant("FUNC_ADD", FUNC_ADD);
    I.constant("FUNC_SUBTRACT", FUNC_SUBTRACT);
    I.constant("FUNC_REVERSE_SUBTRACT", FUNC_REVERSE_SUBTRACT);
    I.constant("ARRAY_BUFFER", ARRAY_BUFFER);
    I.constant("ELEMENT_ARRAY_BUFFER", ELEMENT_ARRAY_BUFFER);
    I.constant("ARRAY_BUFFER_BINDING", ARRAY_BUFFER_BINDING);
    I.constant("ELEMENT_ARRAY_BUFFER_BINDING", ELEMENT_ARRAY_BUFFER_BINDING);
    I.constant("STREAM_DRAW", STREAM_DRAW);
    I.constant("STATIC_DRAW", STATIC_DRAW);
    I.constant("DYNAMIC_DRAW", DYNAMIC_DRAW);
    I.constant("BUFFER_SIZE", BUFFER_SIZE);
    I.constant("BUFFER_USAGE", BUFFER_USAGE);
    I.constant("CULL_FACE", CULL_FACE);
    I.constant("BLEND", BLEND);
    I.constant("DITHER", DITHER);
    I.constant("STENCIL_TEST", STENCIL_TEST);
    I.constant("DEPTH_TEST", DEPTH_TEST);
    I.constant("SCISSOR_TEST", SCISSOR_TEST);
    I.constant("POLYGON_OFFSET_FILL", POLYGON_OFFSET_FILL);
    I.constant("FRONT", FRONT);
    I.constant("BACK", BACK);
    I.constant("FRONT_AND_BACK", FRONT_AND_BACK);
    I.constant("CW", CW);
    I.constant("CCW", CCW);
    I.constant("NO_ERROR", NO_ERROR);
    I.constant("INVALID_ENUM", INVALID_ENUM);
    I.constant("INVALID_VALUE", INVALID_VALUE);
    I.constant("INVALID_OPERATION", INVALID_OPERATION);
    I.constant("OUT_OF_MEMORY", OUT_OF_MEMORY);
    I.constant("INVALID_FRAMEBUFFER_OPERATION", INVALID_FRAMEBUFFER_OPERATION);
    I.constant("NEVER", NEVER);
    I.constant("LESS", LESS);
    I.constant("EQUAL", EQUAL);
    I.constant("LEQUAL", LEQUAL);
    I.constant("GREATER", GREATER);
    I.constant("NOTEQUAL", NOTEQUAL);
    I.constant("GEQUAL", GEQUAL);
    I.constant("ALWAYS", ALWAYS);
    I.constant("BYTE", BYTE);
    I.constant("UNSIGNED_BYTE", UNSIGNED_BYTE);
    I.constant("SHORT", SHORT);
    I.constant("UNSIGNED_SHORT", UNSIGNED_SHORT);
    I.constant("INT", INT);
    I.constant("UNSIGNED_INT", UNSIGNED_INT);
    I.constant("FLOAT", FLOAT);
    I.constant("DEPTH_COMPONENT", DEPTH_COMPONENT);
    I.constant("ALPHA", ALPHA);
    I.constant("RGB", RGB);
    I.constant("RGBA", RGBA);
    I.constant("LUMINANCE", LUMINANCE);
    I.constant("LUMINANCE_ALPHA", LUMINANCE_ALPHA);
    I.constant("RGBA4", RGBA4);
    I.constant("RGB5_A1", RGB5_A1);
    I.constant("RGB565", RGB565);
    I.constant("DEPTH_COMPONENT16", DEPTH_COMPONENT16);
    I.constant("STENCIL_INDEX8", STENCIL_INDEX8);
    I.constant("DEPTH_STENCIL", DEPTH_STENCIL);
    I.constant("FRAGMENT_SHADER", FRAGMENT_SHADER);
    I.constant("VERTEX_SHADER", VERTEX_SHADER);
    I.constant("SHADER_TYPE", SHADER_TYPE);
    I.constant("DELETE_STATUS", DELETE_STATUS);
    I.constant("COMPILE_STATUS", COMPILE_STATUS);
    I.constant("LINK_STATUS", LINK_STATUS);
    I.constant("VALIDATE_STATUS", VALIDATE_STATUS);
    I.constant("ATTACHED_SHADERS", ATTACHED_SHADERS);
    I.constant("ACTIVE_UNIFORMS", ACTIVE_UNIFORMS);
    I.constant("ACTIVE_ATTRIBUTES", ACTIVE_ATTRIBUTES);
    I.constant("CURRENT_PROGRAM", CURRENT_PROGRAM);
    I.constant("FLOAT_VEC2", FLOAT_VEC2);
    I.constant("FLOAT_VEC3", FLOAT_VEC3);
    I.constant("FLOAT_VEC4", FLOAT_VEC4);
    I.constant("INT_VEC2", INT_VEC2);
    I.constant("INT_VEC3", INT_VEC3);
    I.constant("INT_VEC4", INT_VEC4);
    I.constant("BOOL", BOOL);
    I.constant("BOOL_VEC2", BOOL_VEC2);
    I.constant("BOOL_VEC3", BOOL_VEC3);
    I.constant("BOOL_VEC4", BOOL_VEC4);
    I.constant("FLOAT_MAT2", FLOAT_MAT2);
    I.constant("FLOAT_MAT3", FLOAT_MAT3);
    I.constant("FLOAT_MAT4", FLOAT_MAT4);
    I.constant("SAMPLER_2D", SAMPLER_2D);
    I.constant("TEXTURE_2D", TEXTURE_2D);
    I.constant("TEXTURE_CUBE_MAP", TEXTURE_CUBE_MAP);
    I.constant("TEXTURE_BINDING_2D", TEXTURE_BINDING_2D);
    I.constant("ACTIVE_TEXTURE", ACTIVE_TEXTURE);
    for (int u = 0; u < 16; ++u) {
        static const char* kTexNames[16] = {
            "TEXTURE0", "TEXTURE1", "TEXTURE2", "TEXTURE3",
            "TEXTURE4", "TEXTURE5", "TEXTURE6", "TEXTURE7",
            "TEXTURE8", "TEXTURE9", "TEXTURE10", "TEXTURE11",
            "TEXTURE12", "TEXTURE13", "TEXTURE14", "TEXTURE15"
        };
        I.constant(kTexNames[u], TEXTURE0 + static_cast<uint32_t>(u));
    }
    I.constant("NEAREST", NEAREST);
    I.constant("LINEAR", LINEAR);
    I.constant("NEAREST_MIPMAP_NEAREST", NEAREST_MIPMAP_NEAREST);
    I.constant("LINEAR_MIPMAP_NEAREST", LINEAR_MIPMAP_NEAREST);
    I.constant("NEAREST_MIPMAP_LINEAR", NEAREST_MIPMAP_LINEAR);
    I.constant("LINEAR_MIPMAP_LINEAR", LINEAR_MIPMAP_LINEAR);
    I.constant("TEXTURE_MAG_FILTER", TEXTURE_MAG_FILTER);
    I.constant("TEXTURE_MIN_FILTER", TEXTURE_MIN_FILTER);
    I.constant("TEXTURE_WRAP_S", TEXTURE_WRAP_S);
    I.constant("TEXTURE_WRAP_T", TEXTURE_WRAP_T);
    I.constant("REPEAT", REPEAT);
    I.constant("CLAMP_TO_EDGE", CLAMP_TO_EDGE);
    I.constant("MIRRORED_REPEAT", MIRRORED_REPEAT);
    I.constant("UNPACK_ALIGNMENT", UNPACK_ALIGNMENT);
    I.constant("PACK_ALIGNMENT", PACK_ALIGNMENT);
    I.constant("UNPACK_FLIP_Y_WEBGL", UNPACK_FLIP_Y_WEBGL);
    I.constant("UNPACK_PREMULTIPLY_ALPHA_WEBGL", UNPACK_PREMULTIPLY_ALPHA_WEBGL);
    I.constant("FRAMEBUFFER", FRAMEBUFFER);
    I.constant("RENDERBUFFER", RENDERBUFFER);
    I.constant("FRAMEBUFFER_BINDING", FRAMEBUFFER_BINDING);
    I.constant("RENDERBUFFER_BINDING", RENDERBUFFER_BINDING);
    I.constant("COLOR_ATTACHMENT0", COLOR_ATTACHMENT0);
    I.constant("DEPTH_ATTACHMENT", DEPTH_ATTACHMENT);
    I.constant("STENCIL_ATTACHMENT", STENCIL_ATTACHMENT);
    I.constant("FRAMEBUFFER_COMPLETE", FRAMEBUFFER_COMPLETE);
    I.constant("FRAMEBUFFER_INCOMPLETE_ATTACHMENT", FRAMEBUFFER_INCOMPLETE_ATTACHMENT);
    I.constant("FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT", FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT);
    I.constant("FRAMEBUFFER_INCOMPLETE_DIMENSIONS", FRAMEBUFFER_INCOMPLETE_DIMENSIONS);
    I.constant("LINE_WIDTH", LINE_WIDTH);
    I.constant("CULL_FACE_MODE", CULL_FACE_MODE);
    I.constant("FRONT_FACE", FRONT_FACE);
    I.constant("DEPTH_RANGE", DEPTH_RANGE);
    I.constant("DEPTH_WRITEMASK", DEPTH_WRITEMASK);
    I.constant("DEPTH_CLEAR_VALUE", DEPTH_CLEAR_VALUE);
    I.constant("DEPTH_FUNC", DEPTH_FUNC);
    I.constant("VIEWPORT", VIEWPORT);
    I.constant("SCISSOR_BOX", SCISSOR_BOX);
    I.constant("COLOR_CLEAR_VALUE", COLOR_CLEAR_VALUE);
    I.constant("COLOR_WRITEMASK", COLOR_WRITEMASK);
    I.constant("BLEND_EQUATION_RGB", BLEND_EQUATION_RGB);
    I.constant("BLEND_EQUATION_ALPHA", BLEND_EQUATION_ALPHA);
    I.constant("BLEND_DST_RGB", BLEND_DST_RGB);
    I.constant("BLEND_SRC_RGB", BLEND_SRC_RGB);
    I.constant("BLEND_DST_ALPHA", BLEND_DST_ALPHA);
    I.constant("BLEND_SRC_ALPHA", BLEND_SRC_ALPHA);
    I.constant("BLEND_COLOR", BLEND_COLOR);
    I.constant("MAX_TEXTURE_SIZE", MAX_TEXTURE_SIZE);
    I.constant("MAX_VIEWPORT_DIMS", MAX_VIEWPORT_DIMS);
    I.constant("MAX_VERTEX_ATTRIBS", MAX_VERTEX_ATTRIBS);
    I.constant("MAX_VERTEX_UNIFORM_VECTORS", MAX_VERTEX_UNIFORM_VECTORS);
    I.constant("MAX_VARYING_VECTORS", MAX_VARYING_VECTORS);
    I.constant("MAX_COMBINED_TEXTURE_IMAGE_UNITS", MAX_COMBINED_TEXTURE_IMAGE_UNITS);
    I.constant("MAX_VERTEX_TEXTURE_IMAGE_UNITS", MAX_VERTEX_TEXTURE_IMAGE_UNITS);
    I.constant("MAX_TEXTURE_IMAGE_UNITS", MAX_TEXTURE_IMAGE_UNITS);
    I.constant("MAX_FRAGMENT_UNIFORM_VECTORS", MAX_FRAGMENT_UNIFORM_VECTORS);
    I.constant("MAX_RENDERBUFFER_SIZE", MAX_RENDERBUFFER_SIZE);
    I.constant("VENDOR", VENDOR);
    I.constant("RENDERER", RENDERER);
    I.constant("VERSION", VERSION);
    I.constant("SHADING_LANGUAGE_VERSION", SHADING_LANGUAGE_VERSION);
    I.constant("LOW_FLOAT", LOW_FLOAT);
    I.constant("MEDIUM_FLOAT", MEDIUM_FLOAT);
    I.constant("HIGH_FLOAT", HIGH_FLOAT);
    I.constant("LOW_INT", LOW_INT);
    I.constant("MEDIUM_INT", MEDIUM_INT);
    I.constant("HIGH_INT", HIGH_INT);
    if (webgl2) {
        I.constant("MIN", MIN);
        I.constant("MAX", MAX);
        I.constant("RGB8", RGB8);
        I.constant("RGBA8", RGBA8);
        I.constant("DEPTH_COMPONENT24", DEPTH_COMPONENT24);
        I.constant("VERTEX_ARRAY_BINDING", VERTEX_ARRAY_BINDING);
    }
}

void install_webgl_common_members(Iface& I, bool webgl2) {
    install_webgl_constants(I, webgl2);

    I.getter("canvas", [](Realm&) {
        if (const JsValue* c = slot(JsValue::current_this(), "canvas")) return *c;
        return null();
    });
    I.getter("drawingBufferWidth", [](Realm&) {
        return num(static_cast<double>(this_webgl_context().drawing_buffer_width()));
    });
    I.getter("drawingBufferHeight", [](Realm&) {
        return num(static_cast<double>(this_webgl_context().drawing_buffer_height()));
    });

    I.method("getError", 0, [](Realm&, Args) {
        return num(static_cast<double>(this_webgl_context().get_error()));
    });
    I.method("isContextLost", 0, [](Realm&, Args) { return boolean(false); });
    I.method("flush", 0, [](Realm&, Args) { return undefined(); });
    I.method("finish", 0, [](Realm&, Args) { return undefined(); });
    I.method("getContextAttributes", 0, [](Realm&, Args) {
        JsValue o = JsValue::make_object();
        o.set_property("alpha", boolean(true));
        o.set_property("antialias", boolean(false));
        o.set_property("depth", boolean(true));
        o.set_property("failIfMajorPerformanceCaveat", boolean(false));
        o.set_property("powerPreference", str("default"));
        o.set_property("premultipliedAlpha", boolean(true));
        o.set_property("preserveDrawingBuffer", boolean(true));
        o.set_property("stencil", boolean(false));
        return o;
    });
    I.method("getSupportedExtensions", 0, [](Realm&, Args) { return JsValue::make_array(); });
    I.method("getExtension", 1, [](Realm&, Args) { return null(); });

    I.method("clearColor", 4, [](Realm&, Args a) {
        this_webgl_context().clear_color(
            static_cast<float>(to_double(js_arg(a, 0))), static_cast<float>(to_double(js_arg(a, 1))),
            static_cast<float>(to_double(js_arg(a, 2))), static_cast<float>(to_double(js_arg(a, 3))));
        return undefined();
    });
    I.method("clearDepth", 1, [](Realm&, Args a) {
        this_webgl_context().clear_depth(static_cast<float>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("clearStencil", 1, [](Realm&, Args a) {
        this_webgl_context().clear_stencil(static_cast<int>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("clear", 1, [](Realm&, Args a) {
        this_webgl_context().clear(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("viewport", 4, [](Realm&, Args a) {
        this_webgl_context().viewport(
            static_cast<int>(to_double(js_arg(a, 0))), static_cast<int>(to_double(js_arg(a, 1))),
            static_cast<int>(to_double(js_arg(a, 2))), static_cast<int>(to_double(js_arg(a, 3))));
        return undefined();
    });
    I.method("scissor", 4, [](Realm&, Args a) {
        this_webgl_context().scissor(
            static_cast<int>(to_double(js_arg(a, 0))), static_cast<int>(to_double(js_arg(a, 1))),
            static_cast<int>(to_double(js_arg(a, 2))), static_cast<int>(to_double(js_arg(a, 3))));
        return undefined();
    });
    I.method("enable", 1, [](Realm&, Args a) {
        this_webgl_context().enable(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("disable", 1, [](Realm&, Args a) {
        this_webgl_context().disable(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("isEnabled", 1, [](Realm&, Args a) {
        return boolean(this_webgl_context().is_enabled(static_cast<uint32_t>(to_double(js_arg(a, 0)))));
    });
    I.method("colorMask", 4, [](Realm&, Args a) {
        this_webgl_context().color_mask(to_bool(js_arg(a, 0)), to_bool(js_arg(a, 1)),
                                        to_bool(js_arg(a, 2)), to_bool(js_arg(a, 3)));
        return undefined();
    });
    I.method("depthMask", 1, [](Realm&, Args a) {
        this_webgl_context().depth_mask(to_bool(js_arg(a, 0)));
        return undefined();
    });
    I.method("depthFunc", 1, [](Realm&, Args a) {
        this_webgl_context().depth_func(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("depthRange", 2, [](Realm&, Args a) {
        this_webgl_context().depth_range(static_cast<float>(to_double(js_arg(a, 0))),
                                         static_cast<float>(to_double(js_arg(a, 1))));
        return undefined();
    });
    I.method("cullFace", 1, [](Realm&, Args a) {
        this_webgl_context().cull_face(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("frontFace", 1, [](Realm&, Args a) {
        this_webgl_context().front_face(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("lineWidth", 1, [](Realm&, Args a) {
        this_webgl_context().line_width(static_cast<float>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("blendFunc", 2, [](Realm&, Args a) {
        this_webgl_context().blend_func(static_cast<uint32_t>(to_double(js_arg(a, 0))),
                                        static_cast<uint32_t>(to_double(js_arg(a, 1))));
        return undefined();
    });
    I.method("blendFuncSeparate", 4, [](Realm&, Args a) {
        this_webgl_context().blend_func_separate(
            static_cast<uint32_t>(to_double(js_arg(a, 0))), static_cast<uint32_t>(to_double(js_arg(a, 1))),
            static_cast<uint32_t>(to_double(js_arg(a, 2))), static_cast<uint32_t>(to_double(js_arg(a, 3))));
        return undefined();
    });
    I.method("blendEquation", 1, [](Realm&, Args a) {
        this_webgl_context().blend_equation(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("blendEquationSeparate", 2, [](Realm&, Args a) {
        this_webgl_context().blend_equation_separate(static_cast<uint32_t>(to_double(js_arg(a, 0))),
                                                     static_cast<uint32_t>(to_double(js_arg(a, 1))));
        return undefined();
    });
    I.method("blendColor", 4, [](Realm&, Args a) {
        this_webgl_context().blend_color(
            static_cast<float>(to_double(js_arg(a, 0))), static_cast<float>(to_double(js_arg(a, 1))),
            static_cast<float>(to_double(js_arg(a, 2))), static_cast<float>(to_double(js_arg(a, 3))));
        return undefined();
    });
    I.method("pixelStorei", 2, [](Realm&, Args a) {
        this_webgl_context().pixel_storei(static_cast<uint32_t>(to_double(js_arg(a, 0))),
                                          static_cast<int>(to_double(js_arg(a, 1))));
        return undefined();
    });

    // Shaders & Programs
    I.method("createShader", 1, [](Realm& r, Args a) {
        auto ctx = this_webgl_context_ptr();
        return make_webgl_handle(r, "WebGLShader", ctx, ctx->create_shader(static_cast<uint32_t>(to_double(js_arg(a, 0)))));
    });
    I.method("deleteShader", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->delete_shader(webgl_handle_id(js_arg(a, 0), ctx));
        return undefined();
    });
    I.method("isShader", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        return boolean(ctx->is_shader(webgl_handle_id(js_arg(a, 0), ctx)));
    });
    I.method("shaderSource", 2, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->shader_source(webgl_handle_id(js_arg(a, 0), ctx), to_str(js_arg(a, 1)));
        return undefined();
    });
    I.method("getShaderSource", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        return str(ctx->get_shader_source(webgl_handle_id(js_arg(a, 0), ctx)));
    });
    I.method("compileShader", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->compile_shader(webgl_handle_id(js_arg(a, 0), ctx));
        return undefined();
    });
    I.method("getShaderParameter", 2, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        int out = 0; bool is_bool = false;
        if (!ctx->get_shader_parameter(webgl_handle_id(js_arg(a, 0), ctx),
                                       static_cast<uint32_t>(to_double(js_arg(a, 1))), out, is_bool)) {
            return null();
        }
        return is_bool ? boolean(out != 0) : num(static_cast<double>(out));
    });
    I.method("getShaderInfoLog", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        return str(ctx->get_shader_info_log(webgl_handle_id(js_arg(a, 0), ctx)));
    });
    I.method("getShaderPrecisionFormat", 2, [](Realm& r, Args a) {
        auto st = std::make_shared<WebGLPrecisionFormatState>();
        const uint32_t prec = static_cast<uint32_t>(to_double(js_arg(a, 1)));
        if (prec == webgl::LOW_INT || prec == webgl::MEDIUM_INT || prec == webgl::HIGH_INT) {
            st->range_min = 31; st->range_max = 30; st->precision = 0;
        }
        return r.make("WebGLShaderPrecisionFormat", st);
    });

    I.method("createProgram", 0, [](Realm& r, Args) {
        auto ctx = this_webgl_context_ptr();
        return make_webgl_handle(r, "WebGLProgram", ctx, ctx->create_program());
    });
    I.method("deleteProgram", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->delete_program(webgl_handle_id(js_arg(a, 0), ctx));
        return undefined();
    });
    I.method("isProgram", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        return boolean(ctx->is_program(webgl_handle_id(js_arg(a, 0), ctx)));
    });
    I.method("attachShader", 2, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->attach_shader(webgl_handle_id(js_arg(a, 0), ctx), webgl_handle_id(js_arg(a, 1), ctx));
        return undefined();
    });
    I.method("detachShader", 2, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->detach_shader(webgl_handle_id(js_arg(a, 0), ctx), webgl_handle_id(js_arg(a, 1), ctx));
        return undefined();
    });
    I.method("bindAttribLocation", 3, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->bind_attrib_location(webgl_handle_id(js_arg(a, 0), ctx),
                                  static_cast<uint32_t>(to_double(js_arg(a, 1))), to_str(js_arg(a, 2)));
        return undefined();
    });
    I.method("linkProgram", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->link_program(webgl_handle_id(js_arg(a, 0), ctx));
        return undefined();
    });
    I.method("validateProgram", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->validate_program(webgl_handle_id(js_arg(a, 0), ctx));
        return undefined();
    });
    I.method("useProgram", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->use_program(webgl_handle_id(js_arg(a, 0), ctx));
        return undefined();
    });
    I.method("getProgramParameter", 2, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        int out = 0; bool is_bool = false;
        if (!ctx->get_program_parameter(webgl_handle_id(js_arg(a, 0), ctx),
                                        static_cast<uint32_t>(to_double(js_arg(a, 1))), out, is_bool)) {
            return null();
        }
        return is_bool ? boolean(out != 0) : num(static_cast<double>(out));
    });
    I.method("getProgramInfoLog", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        return str(ctx->get_program_info_log(webgl_handle_id(js_arg(a, 0), ctx)));
    });
    I.method("getAttribLocation", 2, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        return num(static_cast<double>(ctx->get_attrib_location(webgl_handle_id(js_arg(a, 0), ctx), to_str(js_arg(a, 1)))));
    });
    I.method("getUniformLocation", 2, [](Realm& r, Args a) {
        auto ctx = this_webgl_context_ptr();
        const uint32_t pid = webgl_handle_id(js_arg(a, 0), ctx);
        const int loc = ctx->get_uniform_location(pid, to_str(js_arg(a, 1)));
        if (loc < 0) return null();
        auto st = std::make_shared<WebGLUniformLocationState>();
        st->ctx = ctx;
        st->program_id = pid;
        st->location = loc;
        return r.make("WebGLUniformLocation", st);
    });
    I.method("getActiveAttrib", 2, [](Realm& r, Args a) {
        auto ctx = this_webgl_context_ptr();
        WebGLActiveVar info;
        if (!ctx->get_active_attrib(webgl_handle_id(js_arg(a, 0), ctx),
                                    static_cast<uint32_t>(to_double(js_arg(a, 1))), info)) return null();
        auto st = std::make_shared<WebGLActiveInfoState>();
        st->info = std::move(info);
        return r.make("WebGLActiveInfo", st);
    });
    I.method("getActiveUniform", 2, [](Realm& r, Args a) {
        auto ctx = this_webgl_context_ptr();
        WebGLActiveVar info;
        if (!ctx->get_active_uniform(webgl_handle_id(js_arg(a, 0), ctx),
                                     static_cast<uint32_t>(to_double(js_arg(a, 1))), info)) return null();
        auto st = std::make_shared<WebGLActiveInfoState>();
        st->info = std::move(info);
        return r.make("WebGLActiveInfo", st);
    });

    auto uniform_loc_of = [](const JsValue& v, const std::shared_ptr<WebGLContext>& ctx) -> int {
        if (v.is_nullish()) return -1;
        if (auto* st = state_of<WebGLUniformLocationState>(v)) {
            if (st->ctx.lock() == ctx && st->program_id == ctx->current_program_id()) return st->location;
            ctx->set_error(webgl::INVALID_OPERATION);
        }
        return -1;
    };

    I.method("uniform1f", 2, [uniform_loc_of](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        float v = static_cast<float>(to_double(js_arg(a, 1)));
        ctx->uniform_floats(uniform_loc_of(js_arg(a, 0), ctx), webgl::FLOAT, &v, 1, 1);
        return undefined();
    });
    I.method("uniform2f", 3, [uniform_loc_of](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        float v[2] = {static_cast<float>(to_double(js_arg(a, 1))), static_cast<float>(to_double(js_arg(a, 2)))};
        ctx->uniform_floats(uniform_loc_of(js_arg(a, 0), ctx), webgl::FLOAT_VEC2, v, 1, 2);
        return undefined();
    });
    I.method("uniform3f", 4, [uniform_loc_of](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        float v[3] = {static_cast<float>(to_double(js_arg(a, 1))), static_cast<float>(to_double(js_arg(a, 2))),
                      static_cast<float>(to_double(js_arg(a, 3)))};
        ctx->uniform_floats(uniform_loc_of(js_arg(a, 0), ctx), webgl::FLOAT_VEC3, v, 1, 3);
        return undefined();
    });
    I.method("uniform4f", 5, [uniform_loc_of](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        float v[4] = {static_cast<float>(to_double(js_arg(a, 1))), static_cast<float>(to_double(js_arg(a, 2))),
                      static_cast<float>(to_double(js_arg(a, 3))), static_cast<float>(to_double(js_arg(a, 4)))};
        ctx->uniform_floats(uniform_loc_of(js_arg(a, 0), ctx), webgl::FLOAT_VEC4, v, 1, 4);
        return undefined();
    });
    I.method("uniform1i", 2, [uniform_loc_of](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        int v = static_cast<int>(to_double(js_arg(a, 1)));
        ctx->uniform_ints(uniform_loc_of(js_arg(a, 0), ctx), webgl::INT, &v, 1, 1);
        return undefined();
    });
    I.method("uniform2i", 3, [uniform_loc_of](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        int v[2] = {static_cast<int>(to_double(js_arg(a, 1))), static_cast<int>(to_double(js_arg(a, 2)))};
        ctx->uniform_ints(uniform_loc_of(js_arg(a, 0), ctx), webgl::INT_VEC2, v, 1, 2);
        return undefined();
    });
    I.method("uniform3i", 4, [uniform_loc_of](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        int v[3] = {static_cast<int>(to_double(js_arg(a, 1))), static_cast<int>(to_double(js_arg(a, 2))),
                    static_cast<int>(to_double(js_arg(a, 3)))};
        ctx->uniform_ints(uniform_loc_of(js_arg(a, 0), ctx), webgl::INT_VEC3, v, 1, 3);
        return undefined();
    });
    I.method("uniform4i", 5, [uniform_loc_of](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        int v[4] = {static_cast<int>(to_double(js_arg(a, 1))), static_cast<int>(to_double(js_arg(a, 2))),
                    static_cast<int>(to_double(js_arg(a, 3))), static_cast<int>(to_double(js_arg(a, 4)))};
        ctx->uniform_ints(uniform_loc_of(js_arg(a, 0), ctx), webgl::INT_VEC4, v, 1, 4);
        return undefined();
    });
    for (int comp = 1; comp <= 4; ++comp) {
        static const char* kFNames[4] = {"uniform1fv", "uniform2fv", "uniform3fv", "uniform4fv"};
        static const char* kINames[4] = {"uniform1iv", "uniform2iv", "uniform3iv", "uniform4iv"};
        I.method(kFNames[comp - 1], 2, [uniform_loc_of, comp](Realm&, Args a) {
            auto ctx = this_webgl_context_ptr();
            auto vals = webgl_read_float_array(js_arg(a, 1));
            if (static_cast<int>(vals.size()) >= comp) {
                ctx->uniform_floats(uniform_loc_of(js_arg(a, 0), ctx), webgl::FLOAT,
                                    vals.data(), static_cast<int>(vals.size()) / comp, comp);
            }
            return undefined();
        });
        I.method(kINames[comp - 1], 2, [uniform_loc_of, comp](Realm&, Args a) {
            auto ctx = this_webgl_context_ptr();
            auto vals = webgl_read_int_array(js_arg(a, 1));
            if (static_cast<int>(vals.size()) >= comp) {
                ctx->uniform_ints(uniform_loc_of(js_arg(a, 0), ctx), webgl::INT,
                                  vals.data(), static_cast<int>(vals.size()) / comp, comp);
            }
            return undefined();
        });
    }
    for (int dim = 2; dim <= 4; ++dim) {
        static const char* kMNames[3] = {"uniformMatrix2fv", "uniformMatrix3fv", "uniformMatrix4fv"};
        I.method(kMNames[dim - 2], 3, [uniform_loc_of, dim](Realm&, Args a) {
            auto ctx = this_webgl_context_ptr();
            auto vals = webgl_read_float_array(js_arg(a, 2));
            if (static_cast<int>(vals.size()) >= dim * dim) {
                ctx->uniform_matrix(uniform_loc_of(js_arg(a, 0), ctx), dim,
                                    to_bool(js_arg(a, 1)), vals.data(), 1);
            }
            return undefined();
        });
    }

    // Buffers & Vertex Attributes
    I.method("createBuffer", 0, [](Realm& r, Args) {
        auto ctx = this_webgl_context_ptr();
        return make_webgl_handle(r, "WebGLBuffer", ctx, ctx->create_buffer());
    });
    I.method("deleteBuffer", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->delete_buffer(webgl_handle_id(js_arg(a, 0), ctx));
        return undefined();
    });
    I.method("isBuffer", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        return boolean(ctx->is_buffer(webgl_handle_id(js_arg(a, 0), ctx)));
    });
    I.method("bindBuffer", 2, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->bind_buffer(static_cast<uint32_t>(to_double(js_arg(a, 0))), webgl_handle_id(js_arg(a, 1), ctx));
        return undefined();
    });
    I.method("bufferData", 3, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        const uint32_t target = static_cast<uint32_t>(to_double(js_arg(a, 0)));
        const JsValue src = js_arg(a, 1);
        const uint32_t usage = static_cast<uint32_t>(to_double(js_arg(a, 2)));
        if (src.type == JsType::Number) {
            const double sz = to_double(src);
            if (sz < 0.0) { ctx->set_error(webgl::INVALID_VALUE); return undefined(); }
            ctx->buffer_data_size(target, static_cast<std::size_t>(sz), usage);
        } else if (is_buffer_source(src)) {
            std::string bytes;
            if (typed_array_bytes(src, bytes)) {
                ctx->buffer_data_bytes(target, reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), usage);
            }
        } else if (src.is_nullish()) {
            ctx->buffer_data_size(target, 0, usage);
        }
        return undefined();
    });
    I.method("bufferSubData", 3, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        const uint32_t target = static_cast<uint32_t>(to_double(js_arg(a, 0)));
        const double off = to_double(js_arg(a, 1));
        if (off < 0.0) { ctx->set_error(webgl::INVALID_VALUE); return undefined(); }
        std::string bytes;
        if (typed_array_bytes(js_arg(a, 2), bytes)) {
            ctx->buffer_sub_data(target, static_cast<std::size_t>(off),
                                 reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
        }
        return undefined();
    });
    I.method("getBufferParameter", 2, [](Realm&, Args a) {
        return num(static_cast<double>(this_webgl_context().get_buffer_parameter(
            static_cast<uint32_t>(to_double(js_arg(a, 0))), static_cast<uint32_t>(to_double(js_arg(a, 1))))));
    });

    I.method("enableVertexAttribArray", 1, [](Realm&, Args a) {
        this_webgl_context().enable_vertex_attrib_array(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("disableVertexAttribArray", 1, [](Realm&, Args a) {
        this_webgl_context().disable_vertex_attrib_array(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("vertexAttribPointer", 6, [](Realm&, Args a) {
        this_webgl_context().vertex_attrib_pointer(
            static_cast<uint32_t>(to_double(js_arg(a, 0))), static_cast<int>(to_double(js_arg(a, 1))),
            static_cast<uint32_t>(to_double(js_arg(a, 2))), to_bool(js_arg(a, 3)),
            static_cast<int>(to_double(js_arg(a, 4))),
            static_cast<std::size_t>(std::max(0.0, to_double(js_arg(a, 5)))));
        return undefined();
    });
    I.method("vertexAttrib1f", 2, [](Realm&, Args a) {
        this_webgl_context().vertex_attrib_4f(static_cast<uint32_t>(to_double(js_arg(a, 0))),
            static_cast<float>(to_double(js_arg(a, 1))), 0.0f, 0.0f, 1.0f);
        return undefined();
    });
    I.method("vertexAttrib2f", 3, [](Realm&, Args a) {
        this_webgl_context().vertex_attrib_4f(static_cast<uint32_t>(to_double(js_arg(a, 0))),
            static_cast<float>(to_double(js_arg(a, 1))), static_cast<float>(to_double(js_arg(a, 2))), 0.0f, 1.0f);
        return undefined();
    });
    I.method("vertexAttrib3f", 4, [](Realm&, Args a) {
        this_webgl_context().vertex_attrib_4f(static_cast<uint32_t>(to_double(js_arg(a, 0))),
            static_cast<float>(to_double(js_arg(a, 1))), static_cast<float>(to_double(js_arg(a, 2))),
            static_cast<float>(to_double(js_arg(a, 3))), 1.0f);
        return undefined();
    });
    I.method("vertexAttrib4f", 5, [](Realm&, Args a) {
        this_webgl_context().vertex_attrib_4f(static_cast<uint32_t>(to_double(js_arg(a, 0))),
            static_cast<float>(to_double(js_arg(a, 1))), static_cast<float>(to_double(js_arg(a, 2))),
            static_cast<float>(to_double(js_arg(a, 3))), static_cast<float>(to_double(js_arg(a, 4))));
        return undefined();
    });

    // Textures
    I.method("createTexture", 0, [](Realm& r, Args) {
        auto ctx = this_webgl_context_ptr();
        return make_webgl_handle(r, "WebGLTexture", ctx, ctx->create_texture());
    });
    I.method("deleteTexture", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->delete_texture(webgl_handle_id(js_arg(a, 0), ctx));
        return undefined();
    });
    I.method("isTexture", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        return boolean(ctx->is_texture(webgl_handle_id(js_arg(a, 0), ctx)));
    });
    I.method("activeTexture", 1, [](Realm&, Args a) {
        this_webgl_context().active_texture(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });
    I.method("bindTexture", 2, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->bind_texture(static_cast<uint32_t>(to_double(js_arg(a, 0))), webgl_handle_id(js_arg(a, 1), ctx));
        return undefined();
    });
    I.method("texParameteri", 3, [](Realm&, Args a) {
        this_webgl_context().tex_parameteri(static_cast<uint32_t>(to_double(js_arg(a, 0))),
            static_cast<uint32_t>(to_double(js_arg(a, 1))), static_cast<int>(to_double(js_arg(a, 2))));
        return undefined();
    });
    I.method("texParameterf", 3, [](Realm&, Args a) {
        this_webgl_context().tex_parameteri(static_cast<uint32_t>(to_double(js_arg(a, 0))),
            static_cast<uint32_t>(to_double(js_arg(a, 1))), static_cast<int>(to_double(js_arg(a, 2))));
        return undefined();
    });
    I.method("texImage2D", 6, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        if (a.size() >= 9) {
            const uint32_t target = static_cast<uint32_t>(to_double(a[0]));
            const int level = static_cast<int>(to_double(a[1]));
            const uint32_t ifmt = static_cast<uint32_t>(to_double(a[2]));
            const int w = static_cast<int>(to_double(a[3]));
            const int h = static_cast<int>(to_double(a[4]));
            const int border = static_cast<int>(to_double(a[5]));
            const uint32_t fmt = static_cast<uint32_t>(to_double(a[6]));
            const uint32_t type = static_cast<uint32_t>(to_double(a[7]));
            std::string bytes;
            if (!a[8].is_nullish() && typed_array_bytes(a[8], bytes)) {
                ctx->tex_image_2d(target, level, ifmt, w, h, border, fmt, type,
                                  reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
            } else {
                ctx->tex_image_2d(target, level, ifmt, w, h, border, fmt, type, nullptr, 0);
            }
        } else if (a.size() >= 6) {
            const uint32_t target = static_cast<uint32_t>(to_double(a[0]));
            const int level = static_cast<int>(to_double(a[1]));
            const uint32_t ifmt = static_cast<uint32_t>(to_double(a[2]));
            const uint32_t fmt = static_cast<uint32_t>(to_double(a[3]));
            const uint32_t type = static_cast<uint32_t>(to_double(a[4]));
            if (auto* img = state_of<ImageDataState>(a[5])) {
                std::string bytes;
                if (typed_array_bytes(img->data, bytes)) {
                    ctx->tex_image_2d(target, level, ifmt, img->width, img->height, 0, fmt, type,
                                      reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
                }
            } else if (auto el = element_of(a[5]); el && is_canvas(*el) && el->canvas_context() &&
                       el->canvas_context()->image_data()) {
                auto im = el->canvas_context()->image_data();
                std::vector<uint8_t> rgba(static_cast<std::size_t>(im->width) * im->height * 4, 0);
                for (std::size_t i = 0; i < im->pixels.size() && i * 4 + 3 < rgba.size(); ++i) {
                    const uint32_t p = im->pixels[i];
                    rgba[i * 4] = static_cast<uint8_t>((p >> 16) & 0xFF);
                    rgba[i * 4 + 1] = static_cast<uint8_t>((p >> 8) & 0xFF);
                    rgba[i * 4 + 2] = static_cast<uint8_t>(p & 0xFF);
                    rgba[i * 4 + 3] = static_cast<uint8_t>((p >> 24) & 0xFF);
                }
                ctx->tex_image_2d(target, level, ifmt, im->width, im->height, 0, fmt, type,
                                  rgba.data(), rgba.size());
            }
        }
        return undefined();
    });
    I.method("texSubImage2D", 7, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        if (a.size() >= 9) {
            std::string bytes;
            if (typed_array_bytes(a[8], bytes)) {
                ctx->tex_sub_image_2d(
                    static_cast<uint32_t>(to_double(a[0])), static_cast<int>(to_double(a[1])),
                    static_cast<int>(to_double(a[2])), static_cast<int>(to_double(a[3])),
                    static_cast<int>(to_double(a[4])), static_cast<int>(to_double(a[5])),
                    static_cast<uint32_t>(to_double(a[6])), static_cast<uint32_t>(to_double(a[7])),
                    reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
            }
        }
        return undefined();
    });
    I.method("generateMipmap", 1, [](Realm&, Args a) {
        this_webgl_context().generate_mipmap(static_cast<uint32_t>(to_double(js_arg(a, 0))));
        return undefined();
    });

    // Framebuffers & Renderbuffers
    I.method("createFramebuffer", 0, [](Realm& r, Args) {
        auto ctx = this_webgl_context_ptr();
        return make_webgl_handle(r, "WebGLFramebuffer", ctx, ctx->create_framebuffer());
    });
    I.method("deleteFramebuffer", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->delete_framebuffer(webgl_handle_id(js_arg(a, 0), ctx));
        return undefined();
    });
    I.method("isFramebuffer", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        return boolean(ctx->is_framebuffer(webgl_handle_id(js_arg(a, 0), ctx)));
    });
    I.method("bindFramebuffer", 2, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->bind_framebuffer(static_cast<uint32_t>(to_double(js_arg(a, 0))), webgl_handle_id(js_arg(a, 1), ctx));
        return undefined();
    });
    I.method("createRenderbuffer", 0, [](Realm& r, Args) {
        auto ctx = this_webgl_context_ptr();
        return make_webgl_handle(r, "WebGLRenderbuffer", ctx, ctx->create_renderbuffer());
    });
    I.method("deleteRenderbuffer", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->delete_renderbuffer(webgl_handle_id(js_arg(a, 0), ctx));
        return undefined();
    });
    I.method("isRenderbuffer", 1, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        return boolean(ctx->is_renderbuffer(webgl_handle_id(js_arg(a, 0), ctx)));
    });
    I.method("bindRenderbuffer", 2, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->bind_renderbuffer(static_cast<uint32_t>(to_double(js_arg(a, 0))), webgl_handle_id(js_arg(a, 1), ctx));
        return undefined();
    });
    I.method("renderbufferStorage", 4, [](Realm&, Args a) {
        this_webgl_context().renderbuffer_storage(
            static_cast<uint32_t>(to_double(js_arg(a, 0))), static_cast<uint32_t>(to_double(js_arg(a, 1))),
            static_cast<int>(to_double(js_arg(a, 2))), static_cast<int>(to_double(js_arg(a, 3))));
        return undefined();
    });
    I.method("framebufferTexture2D", 5, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->framebuffer_texture_2d(
            static_cast<uint32_t>(to_double(js_arg(a, 0))), static_cast<uint32_t>(to_double(js_arg(a, 1))),
            static_cast<uint32_t>(to_double(js_arg(a, 2))), webgl_handle_id(js_arg(a, 3), ctx),
            static_cast<int>(to_double(js_arg(a, 4))));
        return undefined();
    });
    I.method("framebufferRenderbuffer", 4, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        ctx->framebuffer_renderbuffer(
            static_cast<uint32_t>(to_double(js_arg(a, 0))), static_cast<uint32_t>(to_double(js_arg(a, 1))),
            static_cast<uint32_t>(to_double(js_arg(a, 2))), webgl_handle_id(js_arg(a, 3), ctx));
        return undefined();
    });
    I.method("checkFramebufferStatus", 1, [](Realm&, Args a) {
        return num(static_cast<double>(this_webgl_context().check_framebuffer_status(
            static_cast<uint32_t>(to_double(js_arg(a, 0))))));
    });

    // Draw & Readback
    I.method("drawArrays", 3, [](Realm&, Args a) {
        this_webgl_context().draw_arrays(
            static_cast<uint32_t>(to_double(js_arg(a, 0))),
            static_cast<int>(to_double(js_arg(a, 1))),
            static_cast<int>(to_double(js_arg(a, 2))));
        return undefined();
    });
    I.method("drawElements", 4, [](Realm&, Args a) {
        this_webgl_context().draw_elements(
            static_cast<uint32_t>(to_double(js_arg(a, 0))),
            static_cast<int>(to_double(js_arg(a, 1))),
            static_cast<uint32_t>(to_double(js_arg(a, 2))),
            static_cast<std::size_t>(std::max(0.0, to_double(js_arg(a, 3)))));
        return undefined();
    });
    I.method("readPixels", 7, [](Realm&, Args a) {
        auto ctx = this_webgl_context_ptr();
        const int x = static_cast<int>(to_double(js_arg(a, 0)));
        const int y = static_cast<int>(to_double(js_arg(a, 1)));
        const int w = static_cast<int>(to_double(js_arg(a, 2)));
        const int h = static_cast<int>(to_double(js_arg(a, 3)));
        const uint32_t fmt = static_cast<uint32_t>(to_double(js_arg(a, 4)));
        const uint32_t type = static_cast<uint32_t>(to_double(js_arg(a, 5)));
        const JsValue dst = js_arg(a, 6);
        std::vector<uint8_t> rgba;
        if (!ctx->read_pixels(x, y, w, h, fmt, type, rgba)) return undefined();
        if (!rgba.empty() && !typed_array_write(dst, rgba.data(), rgba.size())) {
            ctx->set_error(webgl::INVALID_OPERATION);
        }
        return undefined();
    });

    I.method("getParameter", 1, [](Realm&, Args a) {
        auto& ctx = this_webgl_context();
        const uint32_t p = static_cast<uint32_t>(to_double(js_arg(a, 0)));
        auto arr_f4 = [](const std::array<float, 4>& v) {
            JsValue r = JsValue::make_array();
            for (int i = 0; i < 4; ++i) r.set_property(std::to_string(i), num(v[i]));
            return r;
        };
        auto arr_i4 = [](const std::array<int, 4>& v) {
            JsValue r = JsValue::make_array();
            for (int i = 0; i < 4; ++i) r.set_property(std::to_string(i), num(static_cast<double>(v[i])));
            return r;
        };
        switch (p) {
            case webgl::VENDOR: return str("Litebird");
            case webgl::RENDERER: return str("Litebird Software WebGL");
            case webgl::VERSION: return str(ctx.is_webgl2() ? "WebGL 2.0 (Litebird)" : "WebGL 1.0 (Litebird)");
            case webgl::SHADING_LANGUAGE_VERSION:
                return str(ctx.is_webgl2() ? "WebGL GLSL ES 3.00" : "WebGL GLSL ES 1.00");
            case webgl::MAX_TEXTURE_SIZE:
            case webgl::MAX_RENDERBUFFER_SIZE: return num(WebGLContext::kMaxTextureSize);
            case webgl::MAX_VERTEX_ATTRIBS: return num(WebGLContext::kMaxAttribs);
            case webgl::MAX_TEXTURE_IMAGE_UNITS:
            case webgl::MAX_VERTEX_TEXTURE_IMAGE_UNITS:
            case webgl::MAX_COMBINED_TEXTURE_IMAGE_UNITS: return num(WebGLContext::kMaxTextureUnits);
            case webgl::MAX_VERTEX_UNIFORM_VECTORS:
            case webgl::MAX_FRAGMENT_UNIFORM_VECTORS: return num(128);
            case webgl::MAX_VARYING_VECTORS: return num(16);
            case webgl::MAX_VIEWPORT_DIMS: {
                JsValue r = JsValue::make_array();
                r.set_property("0", num(WebGLContext::kMaxTextureSize));
                r.set_property("1", num(WebGLContext::kMaxTextureSize));
                return r;
            }
            case webgl::VIEWPORT: return arr_i4(ctx.viewport_box());
            case webgl::SCISSOR_BOX: return arr_i4(ctx.scissor_box());
            case webgl::COLOR_CLEAR_VALUE: return arr_f4(ctx.clear_color_value());
            case webgl::BLEND_COLOR: return arr_f4(ctx.blend_color_value());
            case webgl::DEPTH_CLEAR_VALUE: return num(ctx.clear_depth_value());
            case webgl::DEPTH_FUNC: return num(static_cast<double>(ctx.depth_func_value()));
            case webgl::DEPTH_WRITEMASK: return boolean(ctx.depth_mask_value());
            case webgl::COLOR_WRITEMASK: {
                auto m = ctx.color_mask_value();
                JsValue r = JsValue::make_array();
                for (int i = 0; i < 4; ++i) r.set_property(std::to_string(i), boolean(m[i]));
                return r;
            }
            case webgl::CULL_FACE_MODE: return num(static_cast<double>(ctx.cull_face_value()));
            case webgl::FRONT_FACE: return num(static_cast<double>(ctx.front_face_value()));
            case webgl::LINE_WIDTH: return num(ctx.line_width_value());
            case webgl::ACTIVE_TEXTURE: return num(static_cast<double>(ctx.active_texture_enum()));
            case webgl::BLEND_SRC_RGB: return num(static_cast<double>(ctx.blend_src_rgb()));
            case webgl::BLEND_DST_RGB: return num(static_cast<double>(ctx.blend_dst_rgb()));
            case webgl::BLEND_SRC_ALPHA: return num(static_cast<double>(ctx.blend_src_alpha()));
            case webgl::BLEND_DST_ALPHA: return num(static_cast<double>(ctx.blend_dst_alpha()));
            case webgl::BLEND_EQUATION_RGB: return num(static_cast<double>(ctx.blend_eq_rgb()));
            case webgl::BLEND_EQUATION_ALPHA: return num(static_cast<double>(ctx.blend_eq_alpha()));
            case webgl::DEPTH_RANGE: {
                auto dr = ctx.depth_range_value();
                JsValue r = JsValue::make_array();
                r.set_property("0", num(dr[0]));
                r.set_property("1", num(dr[1]));
                return r;
            }
            case webgl::DEPTH_TEST:
            case webgl::SCISSOR_TEST:
            case webgl::BLEND:
            case webgl::CULL_FACE:
            case webgl::DITHER:
            case webgl::STENCIL_TEST:
                return boolean(ctx.is_enabled(p));
            default: return null();
        }
    });

    if (webgl2) {
        I.method("createVertexArray", 0, [](Realm& r, Args) {
            auto ctx = this_webgl_context_ptr();
            return make_webgl_handle(r, "WebGLVertexArrayObject", ctx, ctx->create_vertex_array());
        });
        I.method("deleteVertexArray", 1, [](Realm&, Args a) {
            auto ctx = this_webgl_context_ptr();
            ctx->delete_vertex_array(webgl_handle_id(js_arg(a, 0), ctx));
            return undefined();
        });
        I.method("isVertexArray", 1, [](Realm&, Args a) {
            auto ctx = this_webgl_context_ptr();
            return boolean(ctx->is_vertex_array(webgl_handle_id(js_arg(a, 0), ctx)));
        });
        I.method("bindVertexArray", 1, [](Realm&, Args a) {
            auto ctx = this_webgl_context_ptr();
            ctx->bind_vertex_array(webgl_handle_id(js_arg(a, 0), ctx));
            return undefined();
        });
    }
}

void setup_webgl_rendering_context(Iface& I) { install_webgl_common_members(I, false); }
void setup_webgl2_rendering_context(Iface& I) { install_webgl_common_members(I, true); }

int canvas_attribute_dimension(const Element& el, const char* name, unsigned long fallback) {
    unsigned long value = 0;
    const std::string* text = el.attribute(name);
    const unsigned long parsed = (text && parse_html_non_negative_integer(*text, value)) ? value : fallback;
    return static_cast<int>(std::min<unsigned long>(std::max<unsigned long>(parsed, 1UL), 2147483647UL));
}

void reset_canvas_for_attribute_change(Realm& realm, Element& canvas) {
    auto context = canvas.canvas_context();
    if (!context) return;
    const int w = canvas_attribute_dimension(canvas, "width", 300);
    const int h = canvas_attribute_dimension(canvas, "height", 150);
    context->resize(w, h);
    if (canvas.script_object()) {
        JsValue wrapper = wrap(realm, canvas);
        // Only the 2D rendering context resets drawing state on bitmap resize;
        // WebGL shares the backing ImageData without 2D drawing state.
        if (const JsValue* locked = slot(wrapper, "contextKind"); locked && to_str(*locked) != "2d") {
            return;
        }
        context->reset_drawing_state();
        if (const JsValue* cached_ctx = slot(wrapper, "context2d");
            cached_ctx && cached_ctx->is_object_like()) {
            JsValue obj = *cached_ctx;
            if (slot(obj, "html2dCanvas")) reset_html_canvas_mirrors(obj, *context);
            else sync_canvas_2d_reset_properties(obj, *context);
        }
        return;
    }
    context->reset_drawing_state();
}

// DOM gradients keep the renderer's existing native paint payload. Only the
// WebIDL surface changes: methods live on the realm's prototype and use the
// actual receiver, never a per-instance lambda's captured paint.
// The native paint already lives in JsValue's canvas payload. Keep intrinsic
// platform-object state as well: neither structured-clone walk may serialize
// a CanvasGradient, even with no own properties or after prototype mutation.
struct CanvasGradientState : JsExotic {};

void setup_canvas_gradient(Iface& I) {
    I.method("addColorStop", 2, [](Realm& r, Args args) {
        auto gradient = JsValue::current_this().canvas_gradient_value();
        if (!gradient) throw_illegal_invocation("CanvasGradient");
        require_args(args, 2, "CanvasGradient.addColorStop");
        const double offset = to_double(args[0]);
        if (!std::isfinite(offset))
            js_throw_type_error("CanvasGradient.addColorStop: offset is not a finite double.");
        // WebIDL converts both arguments before the method's range check.
        const std::string color_text = to_str(args[1]);
        if (offset < 0.0 || offset > 1.0)
            throw_dom(r, "IndexSizeError", "The offset is outside the range [0, 1].");
        Color color;
        if (!Color::try_parse(color_text, color, Color::black()))
            throw_dom(r, "SyntaxError", "The color could not be parsed.");
        gradient->add_color_stop(static_cast<float>(offset), color);
        return undefined();
    });
}

// The context owns no factory closure. These operations use the actual
// branded receiver, including borrowed methods.
JsValue canvas_create_gradient(Realm& realm, Args args, const char* owner_slot,
                               const char* interface_name, const char* name,
                               int count) {
    const JsValue receiver = JsValue::current_this();
    auto context = receiver.canvas_context();
    if (!context || !slot(receiver, owner_slot)) throw_illegal_invocation(interface_name);
    require_args(args, count, name);
    std::array<double, 6> values{};
    // WebIDL double conversion is left-to-right and rejects non-finites at
    // each argument, before any later conversion or radial range check.
    for (int i = 0; i < count; ++i) values[i] = to_finite_double(args[i], name);
    if (count == 6 && (values[2] < 0 || values[5] < 0))
        throw_dom(realm, "IndexSizeError", "The radius provided is negative.");
    std::shared_ptr<CanvasGradient> gradient;
    if (count == 4) {
        gradient = context->create_linear_gradient(static_cast<float>(values[0]),
            static_cast<float>(values[1]), static_cast<float>(values[2]), static_cast<float>(values[3]));
    } else if (count == 6) {
        gradient = context->create_radial_gradient(static_cast<float>(values[0]),
            static_cast<float>(values[1]), static_cast<float>(values[2]),
            static_cast<float>(values[3]), static_cast<float>(values[4]), static_cast<float>(values[5]));
    } else {
        // A finite IDL double may overflow float storage. Reduce large angles
        // before narrowing: handing infinity (or a float whose ULP exceeds a
        // turn) to the existing turn-subtraction sampler would never finish.
        // Ordinary angles retain their previous native representation.
        constexpr double tau = 6.28318530717958647692;
        const double angle = std::abs(values[0]) > 1e6 ? std::fmod(values[0], tau) : values[0];
        gradient = context->create_conic_gradient(static_cast<float>(angle),
            static_cast<float>(values[1]), static_cast<float>(values[2]));
    }
    JsValue object = realm.make("CanvasGradient", std::make_shared<CanvasGradientState>());
    // HTML creates the paint in the context's relevant realm, not the realm
    // of a borrowed operation. This traced intrinsic prototype survives an
    // authored prototype change or a removed/navigated frame without retaining
    // the native Realm or its Window.
    if (const JsValue* prototype = slot(receiver, "canvasGradientPrototype"))
        object.property_cell()->prototype = prototype->property_cell();
    object.set_canvas_gradient_value(gradient);
    return object;
}

// TextMetrics is an independent numeric snapshot, not an owner/context edge.
// Keep the existing renderer's twelve measurements, including the em-height
// attributes (specified by HTML but not exposed by every browser).
using TextMetricValues = CanvasRenderingContext2D::TextMetrics;
struct TextMetricsState : JsExotic {
    TextMetricValues values;
};

void setup_text_metrics(Iface& I) {
    static constexpr std::pair<const char*, float TextMetricValues::*> fields[] = {
        {"width", &TextMetricValues::width},
        {"actualBoundingBoxLeft", &TextMetricValues::actual_bounding_box_left},
        {"actualBoundingBoxRight", &TextMetricValues::actual_bounding_box_right},
        {"fontBoundingBoxAscent", &TextMetricValues::font_bounding_box_ascent},
        {"fontBoundingBoxDescent", &TextMetricValues::font_bounding_box_descent},
        {"actualBoundingBoxAscent", &TextMetricValues::actual_bounding_box_ascent},
        {"actualBoundingBoxDescent", &TextMetricValues::actual_bounding_box_descent},
        {"emHeightAscent", &TextMetricValues::em_height_ascent},
        {"emHeightDescent", &TextMetricValues::em_height_descent},
        {"hangingBaseline", &TextMetricValues::hanging_baseline},
        {"alphabeticBaseline", &TextMetricValues::alphabetic_baseline},
        {"ideographicBaseline", &TextMetricValues::ideographic_baseline}
    };
    for (const auto& [name, field] : fields) {
        const std::string getter_name = std::string("get ") + name;
        define_accessor_value(I.proto, name,
            make_function(I.realm, getter_name.c_str(), 0, [field](Realm&, Args) {
                const auto& values = this_state<TextMetricsState>("TextMetrics").values;
                return num(field ? values.*field : 0.0f);
            }), JsValue());
    }
}

JsValue canvas_measure_text(Realm& realm, Args args, const char* owner_slot,
                            const char* interface_name) {
    const JsValue receiver = JsValue::current_this();
    auto context = receiver.canvas_context();
    if (!context || !slot(receiver, owner_slot)) throw_illegal_invocation(interface_name);
    require_args(args, 1, "CanvasRenderingContext2D.measureText");
    auto state = std::make_shared<TextMetricsState>();
    // DOMString conversion runs only after the receiver and arity checks,
    // and before measurement, so authored conversion may change text state.
    state->values = context->measure_text(to_str(args[0]));
    JsValue object = realm.make("TextMetrics", state);
    // Like gradients, the snapshot belongs to the receiver's relevant realm,
    // even when the operation was borrowed or the context's prototype changed.
    if (const JsValue* prototype = slot(receiver, "textMetricsPrototype"))
        object.property_cell()->prototype = prototype->property_cell();
    return object;
}

// Defined after the offscreen state, so source recognition can use its native
// brand without broadening drawImage's separate source dispatch.
JsValue canvas_create_pattern(Realm&, Args, const char*, const char*);

// These weak entries observe document disposal without keeping a canvas,
// document, context or interpreter alive. Adoption is resolved at disposal:
// moving a canvas out before its old document ends preserves it, while moving
// it after disposal does not revive the lost drawing state.
struct CanvasCoordinateLifetime : JsExotic {
    std::weak_ptr<Element> canvas;
    bool lost{false};
};
thread_local std::vector<std::weak_ptr<CanvasCoordinateLifetime>> canvas_coordinate_lifetimes;

struct ScopedJsRoots {
    explicit ScopedJsRoots(std::initializer_list<const JsValue*> values) : values(values) {
        for (const JsValue* value : this->values) Heap::default_heap().register_root(const_cast<JsValue*>(value));
    }
    ~ScopedJsRoots() {
        for (auto it = values.rbegin(); it != values.rend(); ++it) Heap::default_heap().unregister_root(const_cast<JsValue*>(*it));
    }
    ScopedJsRoots(const ScopedJsRoots&) = delete;
    ScopedJsRoots& operator=(const ScopedJsRoots&) = delete;
private:
    std::vector<const JsValue*> values;
};

struct RoundRectCornerInput {
    double x{};
    double y{};
    bool point{false};
};

[[noreturn]] void throw_round_rect_range(JsObject* range_prototype, const std::string& message) {
    JsValue error = js_make_error(JsErrorKind::RangeError, message);
    if (range_prototype) error.property_cell()->prototype = range_prototype;
    js_throw(std::move(error));
}

double round_rect_to_number(const JsValue& value, JsObject* type_error_prototype, const char* interface_name, bool prefix_symbol_error) {
    if (prefix_symbol_error && value.type == JsType::Symbol) {
        js_throw_type_error(std::string("Failed to execute 'roundRect' on '") + interface_name +
                            "': Cannot convert a Symbol value to a number", type_error_prototype);
    }
    return js_to_number(value, type_error_prototype);
}

// Chromium's DOMPointInit conversion for a corner reads the dictionary members
// w, x, y and z (only x/y are used geometrically), with undefined members
// taking their dictionary defaults. The w/z conversions are observable through
// getters/valueOf and can throw, so they are deliberately not skipped.
RoundRectCornerInput round_rect_dictionary_corner(const JsValue& value, JsObject* type_error_prototype, const char* interface_name) {
    RoundRectCornerInput corner;
    corner.point = true;
    for (const char* key : {"w", "x", "y", "z"}) {
        JsValue member = value.get_property(key);
        if (member.is_undefined()) continue;
        const double converted = round_rect_to_number(member, type_error_prototype, interface_name, true);
        if (std::string_view(key) == "x") corner.x = converted;
        else if (std::string_view(key) == "y") corner.y = converted;
    }
    return corner;
}

RoundRectCornerInput round_rect_item_corner(const JsValue& value, JsObject* type_error_prototype, const char* interface_name) {
    if (value.is_array()) {
        // The engine's existing [x, y] corner spelling (Phases 443/454). Reads
        // go through js_array_get so holes, accessors and prototype indices
        // follow ordinary array reads; a missing second axis defaults to 0.
        RoundRectCornerInput corner;
        corner.point = true;
        const double length = round_rect_to_number(value.get_property("length"), type_error_prototype, interface_name, false);
        if (length > 0) corner.x = round_rect_to_number(js_array_get(value, 0), type_error_prototype, interface_name, true);
        if (length > 1) corner.y = round_rect_to_number(js_array_get(value, 1), type_error_prototype, interface_name, true);
        return corner;
    }
    if (value.is_object_like()) return round_rect_dictionary_corner(value, type_error_prototype, interface_name);
    const double radius = round_rect_to_number(value, type_error_prototype, interface_name, true);
    return {radius, radius, false};
}

std::vector<RoundRectCornerInput> round_rect_corners(const JsValue& radii, JsObject* type_error_prototype,
                                                     JsObject* range_prototype, const char* interface_name) {
    if (radii.is_nullish()) return {{0.0, 0.0, false}};
    if (!radii.is_object_like()) return {round_rect_item_corner(radii, type_error_prototype, interface_name)};

    if (radii.is_array() && js_iterates_as_builtin(radii)) {
        // The installed array iterator would read these places directly; doing
        // the same here avoids allocating an iterator for the common radii
        // array while keeping length/index reads at the same points.
        ScopedJsRoots roots{&radii};
        std::vector<RoundRectCornerInput> corners;
        size_t index = 0;
        while (true) {
            const double length = round_rect_to_number(radii.get_property("length"), type_error_prototype, interface_name, false);
            const size_t count = !std::isfinite(length) || length <= 0 ? 0 :
                length >= static_cast<double>(std::numeric_limits<size_t>::max()) ? std::numeric_limits<size_t>::max() :
                static_cast<size_t>(length);
            if (index >= count) break;
            JsValue item = js_array_get(radii, index++);
            ScopedJsRoots item_roots{&item};
            corners.push_back(round_rect_item_corner(item, type_error_prototype, interface_name));
        }
        if (corners.empty() || corners.size() > 4) {
            throw_round_rect_range(range_prototype,
                std::string("Failed to execute 'roundRect' on '") + interface_name + "': " +
                std::to_string(corners.size()) + " radii provided. Between one and four radii are necessary.");
        }
        return corners;
    }

    JsValue method = radii.get_property(kIteratorKey);
    ScopedJsRoots roots{&radii, &method};
    if (method.is_nullish()) {
        // Not a sequence: the object itself is one DOMPointInit corner. An
        // array whose iterator was removed therefore reads x/y/z/w dictionary
        // members (absent on a plain array), not its elements.
        if (radii.is_array()) return {round_rect_dictionary_corner(radii, type_error_prototype, interface_name)};
        return {round_rect_item_corner(radii, type_error_prototype, interface_name)};
    }
    if (!method.is_function()) {
        js_throw_type_error(std::string("Failed to execute 'roundRect' on '") + interface_name +
                            "': @@iterator must be a function", type_error_prototype);
    }
    JsValue iterator = method.call_with_this(radii, {});
    ScopedJsRoots iterator_roots{&iterator};
    if (!iterator.is_object_like()) {
        js_throw_type_error("Result of the Symbol.iterator method is not an object", type_error_prototype);
    }
    JsValue next = iterator.get_property("next");
    ScopedJsRoots next_roots{&next};
    if (!next.is_function()) {
        js_throw_type_error(js_describe_thrown(next) + " is not a function", type_error_prototype);
    }

    std::vector<RoundRectCornerInput> corners;
    // Blink reads and converts sequence items one by one until `done`; the
    // count error is raised only after that final step. Neither the count
    // error nor an item-conversion failure closes the iterator (Chromium 158).
    while (true) {
        JsValue step = js_call(next, iterator, {});
        ScopedJsRoots step_roots{&step};
        if (!step.is_object_like()) {
            js_throw_type_error("Iterator result " + js_describe_thrown(step) + " is not an object", type_error_prototype);
        }
        if (step.get_property("done").is_truthy()) break;
        JsValue item = step.get_property("value");
        ScopedJsRoots item_roots{&item};
        corners.push_back(round_rect_item_corner(item, type_error_prototype, interface_name));
    }
    if (corners.empty() || corners.size() > 4) {
        throw_round_rect_range(range_prototype,
            std::string("Failed to execute 'roundRect' on '") + interface_name + "': " +
            std::to_string(corners.size()) + " radii provided. Between one and four radii are necessary.");
    }
    return corners;
}

// `setLineDash`'s `sequence<unrestricted double>`, converted as Blink's
// sequence converter converts it (Chromium 158): a non-object cannot be
// converted, an object must offer a callable @@iterator, and the iterator is
// pulled one item at a time with each item converted as it arrives. Neither a
// conversion failure nor any other error closes the iterator (no `return`
// call is ever made), and a true array is read by length and index — length
// re-read for every item — without touching @@iterator at all. Conversion
// errors this operation creates carry the Failed-to-execute prefix and the
// operation realm's TypeError prototype; authored exceptions propagate.
[[noreturn]] void throw_dash_type_error(JsObject* error_prototype, const std::string& message) {
    js_throw_type_error(message, error_prototype);
}

// Reads a data property along the prototype chain without running getters
// (an accessor met first reads as absent).
bool describe_raw_lookup(const JsValue& value, const std::string& name, JsValue& out) {
    int guard = 0;
    for (JsObject* obj = value.object_val; obj && guard < 1000; obj = obj->prototype, ++guard) {
        auto it = obj->properties.find(name);
        if (it != obj->properties.end()) {
            if (it->flags & PropertyMap::Accessor) return false;
            out = it->second;
            return true;
        }
    }
    return false;
}

// V8's object description in its @@toPrimitive errors, as Chromium gives
// it: a function by its source; otherwise "#<Name>" when the chain's
// toString is this realm's Object.prototype.toString, else "[object Name]".
// The name is the constructor's, taken from the prototype's own constructor
// data property, or "Object" when there is none. No getter runs.
std::string describe_to_primitive_object(const JsValue& value) {
    JsIntrinsics& intrinsics = JsIntrinsics::get();
    if (value.is_function()) {
        if (intrinsics.function_proto) {
            auto it = intrinsics.function_proto->properties.find("toString");
            if (it != intrinsics.function_proto->properties.end() &&
                !(it->flags & PropertyMap::Accessor) && it->second.is_function()) {
                JsValue fn_to_string = it->second;
                ScopedJsRoots fn_roots{&fn_to_string};
                JsValue source = fn_to_string.call_with_this(value, {});
                ScopedJsRoots source_roots{&source};
                if (source.type == JsType::String) return source.string_val.str();
            }
        }
        return js_to_string(value);
    }
    std::string ctor_name = "Object";
    if (JsObject* proto = value.prototype_object()) {
        auto it = proto->properties.find("constructor");
        if (it != proto->properties.end() && !(it->flags & PropertyMap::Accessor) && it->second.is_function()) {
            JsValue ctor = it->second;
            ScopedJsRoots ctor_roots{&ctor};
            JsValue nm = ctor.get_property("name");
            ScopedJsRoots nm_roots{&nm};
            if (nm.type == JsType::String && !nm.string_val.str().empty())
                ctor_name = nm.string_val.str();
        }
    }
    JsValue intrinsic_ts;
    bool have_intrinsic = false;
    if (intrinsics.object_proto) {
        auto it = intrinsics.object_proto->properties.find("toString");
        if (it != intrinsics.object_proto->properties.end() && !(it->flags & PropertyMap::Accessor) &&
            it->second.is_function()) {
            intrinsic_ts = it->second;
            have_intrinsic = true;
        }
    }
    ScopedJsRoots intrinsic_roots{&intrinsic_ts};
    JsValue ts;
    const bool plain = have_intrinsic && describe_raw_lookup(value, "toString", ts) && ts.is_function() &&
        ts.identity() == intrinsic_ts.identity();
    if (plain) return "#<" + ctor_name + ">";
    if (have_intrinsic) {
        try {
            JsValue tagged = intrinsic_ts.call_with_this(value, {});
            ScopedJsRoots tagged_roots{&tagged};
            if (tagged.type == JsType::String) return tagged.string_val.str();
        } catch (const JsThrow&) {}
    }
    return "[object " + ctor_name + "]";
}

double dash_value_to_number(const JsValue& value, JsObject* error_prototype, const std::string& prefix) {
    if (value.type == JsType::Number) return value.to_number();
    JsValue prim = value;
    ScopedJsRoots prim_roots{&prim};
    if (value.is_object_like()) {
        ScopedJsRoots value_roots{&value};
        JsValue exotic = value.get_property("@@\x01toPrimitive");
        ScopedJsRoots exotic_roots{&exotic};
        if (!exotic.is_nullish()) {
            if (!exotic.is_function()) {
                std::string object_description = describe_to_primitive_object(value);
                throw_dash_type_error(error_prototype, prefix + "'" +
                    (exotic.is_object_like() ? describe_to_primitive_object(exotic) : js_describe_thrown(exotic)) +
                    "' returned for property 'Symbol(Symbol.toPrimitive)' of object '" +
                    object_description + "' is not a function");
            }
            JsValue result = exotic.call_with_this(value, {JsValue::make_string("number")});
            ScopedJsRoots result_roots{&result};
            if (result.is_object_like())
                throw_dash_type_error(error_prototype, prefix + "Cannot convert object to primitive value");
            prim = result;
        } else {
            bool found = false;
            for (const char* name : {"valueOf", "toString"}) {
                JsValue method = value.get_property(name);
                ScopedJsRoots method_roots{&method};
                if (!method.is_function()) continue;
                JsValue result = method.call_with_this(value, {});
                ScopedJsRoots result_roots{&result};
                if (!result.is_object_like()) { prim = result; found = true; break; }
            }
            if (!found)
                throw_dash_type_error(error_prototype, prefix + "Cannot convert object to primitive value");
        }
    }
    if (prim.type == JsType::Symbol)
        throw_dash_type_error(error_prototype, prefix + "Cannot convert a Symbol value to a number");
    if (prim.type == JsType::BigInt)
        throw_dash_type_error(error_prototype, prefix + "Cannot convert a BigInt value to a number");
    return js_to_number(prim, error_prototype);
}

// The DOMString twin of dash_value_to_number: ToString of the assigned value
// (@@toPrimitive with the string hint, else toString then valueOf), with the
// same prefixed, operation-realm TypeErrors. Authored exceptions propagate.
std::string dom_string_value_to_string(const JsValue& value, JsObject* error_prototype, const std::string& prefix) {
    if (value.type == JsType::String) return value.string_val.str();
    JsValue prim = value;
    ScopedJsRoots prim_roots{&prim};
    if (value.is_object_like()) {
        ScopedJsRoots value_roots{&value};
        JsValue exotic = value.get_property("@@\x01toPrimitive");
        ScopedJsRoots exotic_roots{&exotic};
        if (!exotic.is_nullish()) {
            if (!exotic.is_function()) {
                std::string object_description = describe_to_primitive_object(value);
                throw_dash_type_error(error_prototype, prefix + "'" +
                    (exotic.is_object_like() ? describe_to_primitive_object(exotic) : js_describe_thrown(exotic)) +
                    "' returned for property 'Symbol(Symbol.toPrimitive)' of object '" +
                    object_description + "' is not a function");
            }
            JsValue result = exotic.call_with_this(value, {JsValue::make_string("string")});
            ScopedJsRoots result_roots{&result};
            if (result.is_object_like())
                throw_dash_type_error(error_prototype, prefix + "Cannot convert object to primitive value");
            prim = result;
        } else {
            bool found = false;
            for (const char* name : {"toString", "valueOf"}) {
                JsValue method = value.get_property(name);
                ScopedJsRoots method_roots{&method};
                if (!method.is_function()) continue;
                JsValue result = method.call_with_this(value, {});
                ScopedJsRoots result_roots{&result};
                if (!result.is_object_like()) { prim = result; found = true; break; }
            }
            if (!found)
                throw_dash_type_error(error_prototype, prefix + "Cannot convert object to primitive value");
        }
    }
    if (prim.type == JsType::Symbol)
        throw_dash_type_error(error_prototype, prefix + "Cannot convert a Symbol value to a string");
    return js_to_string(prim);
}

std::vector<double> dash_sequence(const JsValue& value, JsObject* error_prototype, const std::string& prefix) {
    if (!value.is_object_like())
        throw_dash_type_error(error_prototype, prefix + "The provided value cannot be converted to a sequence.");
    ScopedJsRoots value_roots{&value};
    std::vector<double> values;
    if (value.is_array()) {
        size_t index = 0;
        while (true) {
            const double length = js_to_number(value.get_property("length"), error_prototype);
            const size_t count = !std::isfinite(length) || length <= 0 ? 0 :
                length >= static_cast<double>(std::numeric_limits<size_t>::max()) ? std::numeric_limits<size_t>::max() :
                static_cast<size_t>(length);
            if (index >= count) break;
            JsValue item = js_array_get(value, index++);
            ScopedJsRoots item_roots{&item};
            values.push_back(dash_value_to_number(item, error_prototype, prefix));
        }
        return values;
    }
    JsValue method = value.get_property(kIteratorKey);
    ScopedJsRoots method_roots{&method};
    if (method.is_nullish())
        throw_dash_type_error(error_prototype, prefix + "The object must have a callable @@iterator property.");
    if (!method.is_function())
        throw_dash_type_error(error_prototype, prefix + "@@iterator must be a callable.");
    JsValue iterator = method.call_with_this(value, {});
    ScopedJsRoots iterator_roots{&iterator};
    if (!iterator.is_object_like())
        throw_dash_type_error(error_prototype, prefix + "Iterator object must be an object.");
    JsValue next = iterator.get_property("next");
    ScopedJsRoots next_roots{&next};
    if (!next.is_function())
        throw_dash_type_error(error_prototype, prefix + "Expected next() function on iterator.");
    while (true) {
        JsValue step = js_call(next, iterator, {});
        ScopedJsRoots step_roots{&step};
        if (!step.is_object_like())
            throw_dash_type_error(error_prototype, prefix + "Expected iterator.next() to return an Object.");
        if (step.get_property("done").is_truthy()) break;
        JsValue item = step.get_property("value");
        ScopedJsRoots item_roots{&item};
        values.push_back(dash_value_to_number(item, error_prototype, prefix));
    }
    return values;
}

// The owner is a traced JS edge, not a native lambda capture or the renderer's
// weak direction-inheritance owner. It keeps a detached canvas's wrapper alive
// while its context is reachable, and lets the collector reclaim the cycle.
// Separate slots brand the two WebIDL interfaces even if script changes a
// context's prototype; neither getter accepts an inheriting/forged receiver.
// The serialised form of a shadow colour, as Chromium answers it:
// `#rrggbb` when opaque, else `rgba(r, g, b, a)` with the alpha trimmed
// to the shortest decimal that reads back to the same byte (0.5, not
// 0.502: Chromium keeps the parsed alpha as a float, the native state
// here quantises it to a byte, and the shortest round-tripping decimal
// is the one Chromium prints for the values pages actually write).
static std::string shadow_colour_string(Color c) {
    if (c.a == 255) return c.to_hex();
    const double alpha = static_cast<double>(c.a) / 255.0;
    std::string text;
    for (int precision = 0; precision <= 6 && text.empty(); ++precision) {
        double scale = 1.0;
        for (int i = 0; i < precision; ++i) scale *= 10.0;
        const double rounded = std::round(alpha * scale) / scale;
        if (std::lround(rounded * 255.0) != c.a) continue;
        std::ostringstream stream;
        stream << std::fixed << std::setprecision(precision) << rounded;
        text = stream.str();
    }
    if (text.empty()) {  // not reached: a fine precision always round-trips
        std::ostringstream stream;
        stream << std::fixed << std::setprecision(3) << alpha;
        text = stream.str();
    }
    if (text.find('.') != std::string::npos) {
        while (!text.empty() && text.back() == '0') text.pop_back();
        if (!text.empty() && text.back() == '.') text.pop_back();
    }
    return "rgba(" + std::to_string(static_cast<int>(c.r)) + ", " +
           std::to_string(static_cast<int>(c.g)) + ", " +
           std::to_string(static_cast<int>(c.b)) + ", " + text + ")";
}

void setup_canvas_2d_context(Iface& I) {
    const bool offscreen = std::string_view(I.def.name) == "OffscreenCanvasRenderingContext2D";
    const char* owner_slot = offscreen ? "offscreen2dCanvas" : "html2dCanvas";
    const char* interface_name = I.def.name;

    // Whether the owner document was discarded (the coordinate lifetimes'
    // death, as the font accessor below reads it): Chromium resets a
    // discarded HTML context's drawing state, and its save/restore are
    // inert there, while brand checks still throw. Measured in
    // Chromium 158 (Phase 1526).
    auto canvas_document_lost = [](const JsValue& receiver) {
        const JsValue* value = slot(receiver, "canvasCoordinateLifetime");
        auto state = value && value->property_cell() ?
            std::dynamic_pointer_cast<CanvasCoordinateLifetime>(value->property_cell()->exotic) : nullptr;
        return state && state->lost;
    };

    if (!offscreen) {
        // HTML's drawing-state methods are interface methods, not closures
        // captured by the context that happened to create them. The native
        // stack is the only drawing-state stack. Restoring also refreshes the
        // internal readback values from native state, without calling script
        // setters or touching own/authored prototype properties.
        I.method("save", 0, [owner_slot, interface_name, canvas_document_lost](Realm&, Args) {
            JsValue self = JsValue::current_this();
            auto context = self.canvas_context();
            if (!context || !slot(self, owner_slot)) throw_illegal_invocation(interface_name);
            if (canvas_document_lost(self)) return undefined();
            context->save();
            return undefined();
        });
        I.method("restore", 0, [owner_slot, interface_name, canvas_document_lost](Realm&, Args) {
            JsValue self = JsValue::current_this();
            auto context = self.canvas_context();
            if (!context || !slot(self, owner_slot)) throw_illegal_invocation(interface_name);
            if (canvas_document_lost(self)) return undefined();
            context->restore();
            sync_html_canvas_mirrors(self, *context);
            return undefined();
        });
        for (const char* name : {"fillStyle", "strokeStyle", "lineWidth", "globalCompositeOperation"}) {
            I.accessor(name,
                [owner_slot, interface_name, name](Realm&) {
                    JsValue self = JsValue::current_this();
                    auto context = self.canvas_context();
                    if (!context || !slot(self, owner_slot)) throw_illegal_invocation(interface_name);
                    return html_canvas_state_get(self, *context, name);
                },
                [owner_slot, interface_name, name](Realm&, const JsValue& value) {
                    JsValue self = JsValue::current_this();
                    auto context = self.canvas_context();
                    if (!context || !slot(self, owner_slot)) throw_illegal_invocation(interface_name);
                    JsValue converted = value;
                    self.set_canvas_state_property(name, converted);
                });
        }
    } else {
        // Offscreen save/restore are prototype methods acting on the actual
        // receiver, as HTML's are above (Phase 1526); formerly each context
        // carried its own closures. The paint mirrors keep their stack
        // alongside the native one, read off the receiver's exotic: a frame
        // is captured only from a valid ordinary mirror (never an author
        // shadow), and restore writes mirrors back directly, never [[Set]].
        I.method("save", 0, [owner_slot, interface_name](Realm&, Args) {
            JsValue self = JsValue::current_this();
            auto context = self.canvas_context();
            if (!context || !slot(self, owner_slot)) throw_illegal_invocation(interface_name);
            auto* mirrors = state_of<OffscreenPaintMirrors>(self);
            size_t depth = 0;
            if (mirrors) {
                depth = context->dbg_stack();
                mirrors->saved.resize(depth); // a resize/reset may have cleared it
            }
            context->save();
            if (!mirrors || context->dbg_stack() == depth) return undefined(); // stack cap
            std::array<JsValue, 4> frame = {context->fill_paint, context->stroke_paint};
            const auto& properties = self.property_cell()->properties;
            // The renderer's legacy setters accept invalid values. Do not
            // synchronize from those corrupted fields: the intervening mirror
            // can coincidentally be the browser's correct answer. Only save a
            // value when its ordinary mirror is valid and is not an author
            // shadow. Object paints retain their established identity path.
            for (size_t i = 0; i < frame.size(); ++i) {
                if (!frame[i].is_undefined()) continue;
                auto own = properties.find(mirrors->names[i]);
                if (own != properties.end() && (mirrors->author_defined[i] ||
                    own->flags != PropertyMap::Default)) continue;
                if (i < 2) {
                    if (own == properties.end()) {
                        // No mirror slot (the author deleted one, Phase
                        // 1526): capture the native colour, as Chromium's
                        // prototype accessors read native state. Restore
                        // writes it back only if a slot exists again by then.
                        frame[i] = HtmlPaintMirrors::colour(
                            i == 0 ? context->fill_style : context->stroke_style);
                    } else if (own->second.type == JsType::String) {
                        const auto text = own->second.to_string();
                        const Color colour = i == 0 ? context->fill_style : context->stroke_style;
                        // The overwhelmingly common canonical opaque form is
                        // already the correct answer. Avoid reparsing it on
                        // every save in a drawing loop, but only when it still
                        // agrees with the native field.
                        static constexpr char hex[] = "0123456789abcdef";
                        if (text.size() == 7 && colour.a == 255 && text[0] == '#' &&
                            text[1] == hex[colour.r >> 4] && text[2] == hex[colour.r & 15] &&
                            text[3] == hex[colour.g >> 4] && text[4] == hex[colour.g & 15] &&
                            text[5] == hex[colour.b >> 4] && text[6] == hex[colour.b & 15]) {
                            frame[i] = own->second;
                        } else {
                            CssColor parsed;
                            if (CssColor::parse(text, parsed) && parsed.legacy_srgb && !parsed.is_currentcolor)
                                frame[i] = HtmlPaintMirrors::colour(colour);
                        }
                    }
                } else if (i == 2 && (own == properties.end() ||
                                      own->second.type == JsType::Number ||
                                      own->second.type == JsType::String ||
                                      own->second.type == JsType::Boolean)) {
                    // The legacy setter stores its original value in the
                    // mirror, even when it converted a string or boolean to
                    // the native width. Only use it when both conversions
                    // agree: the legacy parser accepts e.g. "3px", which
                    // Web IDL's number conversion rejects. No object is
                    // converted here, so save() cannot call valueOf again.
                    const double width = own == properties.end() ?
                        static_cast<double>(context->line_width) : js_to_number(own->second);
                    const float native = context->line_width;
                    if (std::isfinite(width) && width >= 0 && std::isfinite(native) &&
                        native >= 0 && static_cast<float>(width) == native)
                        frame[i] = num(native);
                } else if (i == 3 && (own == properties.end() ||
                                      own->second.type == JsType::String)) {
                    static const std::array<const char*, 26> operations = {
                        "source-over", "source-in", "source-out", "source-atop",
                        "destination-over", "destination-in", "destination-out", "destination-atop",
                        "lighter", "copy", "xor", "multiply", "screen", "overlay", "darken", "lighten",
                        "color-dodge", "color-burn", "hard-light", "soft-light", "difference", "exclusion",
                        "hue", "saturation", "color", "luminosity"};
                    const auto& op = context->global_composite_operation;
                    if (std::find(operations.begin(), operations.end(), op) != operations.end())
                        frame[i] = str(op);
                }
            }
            mirrors->saved.push_back(std::move(frame));
            return undefined();
        });
        I.method("restore", 0, [owner_slot, interface_name](Realm&, Args) {
            JsValue self = JsValue::current_this();
            auto context = self.canvas_context();
            if (!context || !slot(self, owner_slot)) throw_illegal_invocation(interface_name);
            auto* mirrors = state_of<OffscreenPaintMirrors>(self);
            if (!mirrors) {
                context->restore();
                return undefined();
            }
            const size_t depth = context->dbg_stack();
            mirrors->saved.resize(depth);
            if (!depth) return undefined(); // an empty restore is a true no-op
            auto frame = std::move(mirrors->saved.back());
            mirrors->saved.pop_back();
            context->restore();
            auto& properties = self.property_cell()->properties;
            for (size_t i = 0; i < frame.size(); ++i) {
                if (frame[i].is_undefined()) continue;
                const char* name = OffscreenPaintMirrors::names[i];
                auto own = properties.find(name);
                if (own == properties.end() || mirrors->author_defined[i] ||
                    own->flags != PropertyMap::Default) continue;
                // Direct mirror write, not [[Set]]: no author setter and no
                // second parse/mutation of the renderer's restored colour.
                // An absent own slot stays absent; the live getter answers it.
                own->second = std::move(frame[i]);
            }
            return undefined();
        });
    }

    I.getter("canvas", [owner_slot, interface_name](Realm&) {
        const JsValue receiver = JsValue::current_this();
        const JsValue* owner = slot(receiver, owner_slot);
        if (!receiver.canvas_context() || !owner) throw_illegal_invocation(interface_name);
        return *owner;
    });
    for (const char* name : {"moveTo", "lineTo", "rect", "bezierCurveTo", "quadraticCurveTo", "arc", "arcTo", "ellipse", "roundRect"}) {
        const bool move = std::string_view(name) == "moveTo";
        const bool rect = std::string_view(name) == "rect";
        const bool bezier = std::string_view(name) == "bezierCurveTo";
        const bool quadratic = std::string_view(name) == "quadraticCurveTo";
        const bool arc = std::string_view(name) == "arc";
        const bool arc_to = std::string_view(name) == "arcTo";
        const bool ellipse = std::string_view(name) == "ellipse";
        const bool round_rect = std::string_view(name) == "roundRect";
        const int count = ellipse ? 7 : bezier ? 6 : (arc || arc_to) ? 5 : (rect || quadratic || round_rect) ? 4 : 2;
        // Numeric CanvasPath operations need no native Realm. In particular a
        // saved function remains callable after its originating frame ends;
        // receiver validation/conversion and OffscreenCanvas drawing still run.
        // Retain no interpreter pointer and use the usual method descriptors.
        JsValue operation = js_make_method(name, count,
            [owner_slot, interface_name, name, move, rect, bezier, quadratic, arc, arc_to, ellipse, round_rect, count, offscreen](Args args) {
            const JsValue receiver = JsValue::current_this();
            // This JS edge is traced with the function, including after realm
            // shutdown. Never capture a raw interpreter or an entire context.
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            if (args.size() < static_cast<size_t>(count))
                js_throw_type_error(std::string("Failed to execute '") + name + "' on '" + interface_name +
                                    "': " + std::to_string(count) + " arguments required, but only " + std::to_string(args.size()) +
                                    " present.", error_prototype);
            // CanvasPath uses unrestricted doubles: convert every argument in
            // order, then let the existing native operation ignore non-finites.
            // Only engine-created conversion errors use this operation's realm;
            // authored exceptions keep their original object and prototype.
            double values[7] = {};
            for (int i = 0; i < count; ++i) values[i] = js_to_number(args[i], error_prototype);
            // Chromium narrows arc, arcTo and ellipse coordinates before checking for finite
            // values and a negative radius: overflow is ignored and a negative
            // radius underflowing to -0 does not throw. Validation still runs
            // after all IDL conversions and before the HTML drawing-loss check.
            // The operation realm's DOMException prototype is a traced capture.
            float arc_values[7] = {};
            if (arc || arc_to || ellipse) {
                for (int i = 0; i < count; ++i) {
                    arc_values[i] = static_cast<float>(values[i]);
                    if (!std::isfinite(arc_values[i])) return undefined();
                }
                const int radius_index = arc_to ? 4 : 2;
                const int invalid_radius = arc_values[radius_index] < 0 ? radius_index :
                    (ellipse && arc_values[3] < 0 ? 3 : -1);
                if (invalid_radius >= 0) {
                    char radius[64];
                    std::snprintf(radius, sizeof(radius), "%g", static_cast<double>(arc_values[invalid_radius]));
                    const char* axis = ellipse ? (invalid_radius == 2 ? "major-axis " : "minor-axis ") : "";
                    js_throw(make_dom_exception_with_prototype(JsValue::current_captured()[1].property_cell(),
                        "IndexSizeError", std::string("Failed to execute '") + name + "' on '" + interface_name +
                        "': The " + axis + "radius provided (" + radius + ") is negative."));
                }
            }
            std::vector<Point> round_corners;
            if (round_rect) {
                JsObject* range_prototype = JsValue::current_captured()[1].property_cell();
                const JsValue radii = args.size() >= 5 ? args[4] : JsValue::make_undefined();
                const std::vector<RoundRectCornerInput> inputs =
                    round_rect_corners(radii, error_prototype, range_prototype, interface_name);
                const float coordinates[4] = {static_cast<float>(values[0]), static_cast<float>(values[1]),
                                              static_cast<float>(values[2]), static_cast<float>(values[3])};
                if (!std::isfinite(coordinates[0]) || !std::isfinite(coordinates[1]) ||
                    !std::isfinite(coordinates[2]) || !std::isfinite(coordinates[3])) return undefined();
                const auto radius_text = [](float value) {
                    char text[64];
                    std::snprintf(text, sizeof(text), "%g", static_cast<double>(value));
                    return std::string(text);
                };
                // Validate the radii as supplied, in order. A corner with a
                // non-finite float axis stops the call silently; a finite
                // negative axis throws before any later corner is considered.
                for (const RoundRectCornerInput& input : inputs) {
                    const float rx = static_cast<float>(input.x);
                    const float ry = static_cast<float>(input.y);
                    if (!std::isfinite(rx) || !std::isfinite(ry)) return undefined();
                    if (rx < 0.0f) {
                        throw_round_rect_range(range_prototype,
                            std::string("Failed to execute 'roundRect' on '") + interface_name + "': " +
                            (input.point ? "X-radius value " : "Radius value ") + radius_text(rx) + " is negative.");
                    }
                    if (ry < 0.0f) {
                        throw_round_rect_range(range_prototype,
                            std::string("Failed to execute 'roundRect' on '") + interface_name + "': " +
                            (input.point ? "Y-radius value " : "Radius value ") + radius_text(ry) + " is negative.");
                    }
                }
                std::vector<RoundRectCornerInput> spread;
                if (inputs.size() == 1) spread = {inputs[0], inputs[0], inputs[0], inputs[0]};
                else if (inputs.size() == 2) spread = {inputs[0], inputs[1], inputs[0], inputs[1]};
                else if (inputs.size() == 3) spread = {inputs[0], inputs[1], inputs[2], inputs[1]};
                else spread = inputs;
                round_corners.reserve(spread.size());
                for (const RoundRectCornerInput& input : spread)
                    round_corners.push_back(Point{static_cast<float>(input.x), static_cast<float>(input.y)});
            }
            // HTML drawing state is lost when its document is discarded, not
            // when this function's realm ends. Check after conversion: authored
            // valueOf may remove/navigate the receiver's frame. Offscreen state
            // is independent of any Window/document lifetime.
            if (!offscreen) {
                const JsValue* value = slot(receiver, "canvasCoordinateLifetime");
                auto state = value && value->property_cell() ?
                    std::dynamic_pointer_cast<CanvasCoordinateLifetime>(value->property_cell()->exotic) : nullptr;
                if (state && state->lost) return undefined();
            }
            if (round_rect) context->round_rect(static_cast<float>(values[0]), static_cast<float>(values[1]),
                                                static_cast<float>(values[2]), static_cast<float>(values[3]),
                                                round_corners[0], round_corners[1], round_corners[2], round_corners[3]);
            else if (ellipse) context->ellipse(arc_values[0], arc_values[1], arc_values[2], arc_values[3],
                                          arc_values[4], arc_values[5], arc_values[6],
                                          args.size() >= 8 && args[7].is_truthy());
            else if (arc_to) context->arc_to(arc_values[0], arc_values[1], arc_values[2], arc_values[3], arc_values[4]);
            else if (arc) context->arc(arc_values[0], arc_values[1], arc_values[2], arc_values[3], arc_values[4],
                                  args.size() >= 6 && args[5].is_truthy());
            else if (bezier) context->bezier_curve_to(static_cast<float>(values[0]), static_cast<float>(values[1]),
                                               static_cast<float>(values[2]), static_cast<float>(values[3]),
                                               static_cast<float>(values[4]), static_cast<float>(values[5]));
            else if (quadratic) context->quadratic_curve_to(static_cast<float>(values[0]), static_cast<float>(values[1]),
                                                        static_cast<float>(values[2]), static_cast<float>(values[3]));
            else if (rect) context->rect(static_cast<float>(values[0]), static_cast<float>(values[1]),
                                    static_cast<float>(values[2]), static_cast<float>(values[3]));
            else if (move) context->move_to(static_cast<float>(values[0]), static_cast<float>(values[1]));
            else context->line_to(static_cast<float>(values[0]), static_cast<float>(values[1]));
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        if (round_rect) operation.set_payload_captured({type_error_prototype, JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::RangeError)])});
        else if (arc || arc_to || ellipse) operation.set_payload_captured({type_error_prototype, JsValue::make_object(I.realm.proto("DOMException"))});
        else operation.set_payload_captured({type_error_prototype});
        define_method_value(I.proto, name, std::move(operation));
    }
    for (const char* name : {"beginPath", "closePath"}) {
        const bool begin = std::string_view(name) == "beginPath";
        I.method(name, 0, [owner_slot, interface_name, begin](Realm&, Args) {
            const JsValue receiver = JsValue::current_this();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot)) throw_illegal_invocation(interface_name);
            if (begin) context->begin_path();
            else context->close_path();
            return undefined();
        });
    }
    I.method("getLineDash", 0, [owner_slot, interface_name](Realm&, Args) {
        const JsValue receiver = JsValue::current_this();
        auto context = receiver.canvas_context();
        if (!context || !slot(receiver, owner_slot)) throw_illegal_invocation(interface_name);
        const auto& dashes = context->get_line_dash();
        std::vector<JsValue> values;
        values.reserve(dashes.size());
        for (float dash : dashes) values.push_back(num(dash));
        JsValue result = JsValue::make_array(values);
        // Canvas returns the ordinary array in the context's relevant realm,
        // including when the operation is borrowed from another realm.
        if (const JsValue* prototype = slot(receiver, "lineDashArrayPrototype"))
            result.property_cell()->prototype = prototype->property_cell();
        return result;
    });
    {
        // Like the CanvasPath operations above, this operation needs no native
        // Realm: a saved function remains callable after its originating realm
        // ends, with the traced operation-realm TypeError prototype. Unlike
        // those operations it is not stopped by HTML document loss: Chromium
        // still takes the dash on a removed frame's retained context.
        JsValue operation = js_make_method("setLineDash", 1,
            [owner_slot, interface_name](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            if (args.size() < 1)
                js_throw_type_error(std::string("Failed to execute 'setLineDash' on '") + interface_name +
                                    "': 1 argument required, but only " + std::to_string(args.size()) + " present.",
                                    error_prototype);
            const std::string prefix = std::string("Failed to execute 'setLineDash' on '") + interface_name + "': ";
            const std::vector<double> values = dash_sequence(args[0], error_prototype, prefix);
            std::vector<float> segments;
            segments.reserve(values.size());
            for (const double value : values) {
                // The dash list is validated as the doubles it was given as:
                // a negative or non-finite value abandons the whole call and
                // the previous dash stays.
                if (!std::isfinite(value) || value < 0.0) return undefined();
                // Finite overflow saturates to the largest float, as Blink's
                // double-to-float conversion does, rather than to infinity.
                segments.push_back(value > static_cast<double>(std::numeric_limits<float>::max())
                    ? std::numeric_limits<float>::max() : static_cast<float>(value));
            }
            context->set_line_dash(segments);
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        operation.set_payload_captured({type_error_prototype});
        define_method_value(I.proto, "setLineDash", std::move(operation));
    }
    {
        // lineDashOffset is a shared prototype accessor, not the renderer's
        // captured-owner own accessor: brand-checked, converting its value as
        // an unrestricted double (the dash conversion above, with this
        // property's prefix), ignoring a non-finite result and narrowing to
        // float with saturation, like setLineDash. It needs no native Realm
        // and is not stopped by HTML document loss: a saved accessor keeps
        // working after its originating realm ends, its errors carrying the
        // traced operation-realm TypeError prototype.
        const std::string offset_prefix = std::string("Failed to set the 'lineDashOffset' property on '") + interface_name + "': ";
        JsValue getter = js_make_method("get lineDashOffset", 0,
            [owner_slot, interface_name](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            return num(static_cast<double>(context->line_dash_offset));
        });
        JsValue setter = js_make_method("set lineDashOffset", 1,
            [owner_slot, offset_prefix](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            const double value = dash_value_to_number(args.size() ? args[0] : undefined(), error_prototype, offset_prefix);
            if (!std::isfinite(value)) return undefined();
            const float maximum = std::numeric_limits<float>::max();
            context->line_dash_offset = value > static_cast<double>(maximum) ? maximum
                : value < -static_cast<double>(maximum) ? -maximum
                : static_cast<float>(value);
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        getter.set_payload_captured({type_error_prototype});
        setter.set_payload_captured({type_error_prototype});
        define_accessor_value(I.proto, "lineDashOffset", getter, setter);
    }
    {
        // globalAlpha is a shared prototype accessor, not the renderer's
        // captured-owner own accessor: brand-checked before any conversion,
        // converting its value as an unrestricted double (the dash conversion
        // above, with this property's prefix). A non-finite result, or one
        // outside [0, 1], is ignored and the previous value retained; an
        // accepted value is stored as a double, so readback is exact.
        // Errors carry the operation realm's traced TypeError prototype, so
        // a saved accessor keeps working after its realm ends; and there is
        // no document-lifetime rejection, like lineDashOffset.
        const std::string alpha_prefix = std::string("Failed to set the 'globalAlpha' property on '") + interface_name + "': ";
        JsValue getter = js_make_method("get globalAlpha", 0,
            [owner_slot, interface_name](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            return num(context->global_alpha);
        });
        JsValue setter = js_make_method("set globalAlpha", 1,
            [owner_slot, alpha_prefix](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            const double value = dash_value_to_number(args.size() ? args[0] : undefined(), error_prototype, alpha_prefix);
            if (!std::isfinite(value) || value < 0.0 || value > 1.0) return undefined();
            // An assignment equal to the current alpha is skipped entirely,
            // as in Blink: assigning -0 over 0 (or 0 over -0) retains the
            // previous sign, since -0 == 0.
            if (value == context->global_alpha) return undefined();
            context->global_alpha = value;
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        getter.set_payload_captured({type_error_prototype});
        setter.set_payload_captured({type_error_prototype});
        define_accessor_value(I.proto, "globalAlpha", getter, setter);
    }
    for (const char* name : {"imageSmoothingEnabled", "imageSmoothingQuality"}) {
        // Both are shared receiver-checked accessors. The boolean converts
        // without consulting object methods (even for Symbol); the enum uses
        // DOMString's string hint and silently retains the previous value for
        // strings outside its exact three spellings. The native fields already
        // participate in save/restore, reset and resize; sampling is untouched.
        const bool enabled = std::string_view(name) == "imageSmoothingEnabled";
        const std::string getter_name = std::string("get ") + name;
        const std::string setter_name = std::string("set ") + name;
        const std::string prefix = std::string("Failed to set the '") + name + "' property on '" + interface_name + "': ";
        JsValue getter = js_make_method(getter_name.c_str(), 0,
            [owner_slot, enabled](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            return enabled ? JsValue::make_boolean(context->image_smoothing_enabled) :
                             JsValue::make_string(context->image_smoothing_quality);
        });
        JsValue setter = js_make_method(setter_name.c_str(), 1,
            [owner_slot, enabled, prefix](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            const JsValue value = args.empty() ? undefined() : args[0];
            if (enabled) {
                context->image_smoothing_enabled = value.is_truthy();
            } else {
                const std::string text = dom_string_value_to_string(value, error_prototype, prefix);
                if (text == "low" || text == "medium" || text == "high")
                    context->image_smoothing_quality = text;
            }
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        getter.set_payload_captured({type_error_prototype});
        setter.set_payload_captured({type_error_prototype});
        define_accessor_value(I.proto, name, getter, setter);
    }
    {
        // direction is a shared prototype accessor, not the renderer's
        // captured-owner own accessor: brand-checked before any conversion,
        // converting its value as a DOMString (the string twin of the dash
        // conversion above, with this property's prefix). Only the exact
        // strings "ltr", "rtl" and "inherit" are taken; anything else the
        // conversion yields is ignored and the previous value retained.
        // Errors carry the operation realm's traced TypeError prototype, so
        // a saved accessor keeps working after its realm ends; and there is
        // no document-lifetime rejection, like globalAlpha.
        const std::string direction_prefix = std::string("Failed to set the 'direction' property on '") + interface_name + "': ";
        JsValue getter = js_make_method("get direction", 0,
            [owner_slot, interface_name](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            return JsValue::make_string(context->direction);
        });
        JsValue setter = js_make_method("set direction", 1,
            [owner_slot, direction_prefix](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            const std::string value = dom_string_value_to_string(args.size() ? args[0] : undefined(), error_prototype, direction_prefix);
            if (value == "ltr" || value == "rtl" || value == "inherit")
                context->direction = value;
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        getter.set_payload_captured({type_error_prototype});
        setter.set_payload_captured({type_error_prototype});
        define_accessor_value(I.proto, "direction", getter, setter);
    }
    {
        // The four shadow members are shared prototype accessors like
        // globalAlpha: brand-checked before any conversion, shadowColor
        // converting as a DOMString and the three lengths as unrestricted
        // doubles, each with this property's prefix. An unparseable colour
        // is ignored and the previous colour retained; a blur that is
        // negative or non-finite is ignored, as are non-finite offsets;
        // accepted lengths are narrowed through float, as Blink stores
        // them. There is no document-lifetime rejection, like globalAlpha:
        // Chromium resets a discarded HTML context's shadow fields when
        // its document goes away (discard_canvas_document below) and later
        // setters still work there.
        static constexpr std::array<const char*, 4> shadow_names = {
            "shadowColor", "shadowBlur", "shadowOffsetX", "shadowOffsetY"};
        for (int which = 0; which < 4; ++which) {
            const char* name = shadow_names[which];
            const std::string prefix = std::string("Failed to set the '") + name +
                "' property on '" + interface_name + "': ";
            const std::string getter_name = std::string("get ") + name;
            const std::string setter_name = std::string("set ") + name;
            JsValue getter = js_make_method(getter_name.c_str(), 0,
                [owner_slot, interface_name, which](Args) {
                const JsValue receiver = JsValue::current_this();
                JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
                auto context = receiver.canvas_context();
                if (!context || !slot(receiver, owner_slot))
                    js_throw_type_error("Illegal invocation", error_prototype);
                if (which == 0) return str(shadow_colour_string(context->shadow_color));
                return num(which == 1 ? context->shadow_blur
                         : which == 2 ? context->shadow_offset_x
                                      : context->shadow_offset_y);
            });
            JsValue setter = js_make_method(setter_name.c_str(), 1,
                [owner_slot, prefix, which](Args args) {
                const JsValue receiver = JsValue::current_this();
                JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
                auto context = receiver.canvas_context();
                if (!context || !slot(receiver, owner_slot))
                    js_throw_type_error("Illegal invocation", error_prototype);
                const JsValue value = args.size() ? args[0] : undefined();
                if (which == 0) {
                    const std::string text =
                        dom_string_value_to_string(value, error_prototype, prefix);
                    Color parsed;
                    if (Color::try_parse(text, parsed, Color::black()))
                        context->shadow_color = parsed;
                } else {
                    const double number =
                        dash_value_to_number(value, error_prototype, prefix);
                    if (!std::isfinite(number)) return undefined();
                    // Blink narrows through float with saturation at the
                    // float range, not overflow to infinity (1e308 reads
                    // back as the largest float).
                    const double limit =
                        static_cast<double>(std::numeric_limits<float>::max());
                    const float narrowed = static_cast<float>(
                        std::clamp(number, -limit, limit));
                    if (which == 1) {
                        if (number < 0.0) return undefined();
                        context->shadow_blur = static_cast<double>(narrowed);
                    } else if (which == 2) {
                        context->shadow_offset_x = narrowed;
                    } else {
                        context->shadow_offset_y = narrowed;
                    }
                }
                return undefined();
            });
            const JsValue type_error_prototype = JsValue::make_object(
                I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
            getter.set_payload_captured({type_error_prototype});
            setter.set_payload_captured({type_error_prototype});
            define_accessor_value(I.proto, name, getter, setter);
        }
    }
    {
        // textAlign is a shared prototype accessor like direction:
        // brand-checked before any conversion, converting its value as a
        // DOMString with this property's prefix. Only the exact enum
        // strings are taken; anything else is ignored and the previous
        // value retained. Errors carry the operation realm's traced
        // TypeError prototype; and there is no document-lifetime
        // rejection, like direction: a removed frame's retained context
        // still takes a textAlign (Chromium 158, Phase 1544).
        const std::string textAlign_prefix = std::string("Failed to set the 'textAlign' property on '") + interface_name + "': ";
        JsValue getter = js_make_method("get textAlign", 0,
            [owner_slot, interface_name](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            return JsValue::make_string(context->text_align);
        });
        JsValue setter = js_make_method("set textAlign", 1,
            [owner_slot, textAlign_prefix](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            const std::string value = dom_string_value_to_string(args.size() ? args[0] : undefined(), error_prototype, textAlign_prefix);
            if (value == "start" || value == "end" || value == "left" || value == "right" || value == "center")
                context->text_align = value;
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        getter.set_payload_captured({type_error_prototype});
        setter.set_payload_captured({type_error_prototype});
        define_accessor_value(I.proto, "textAlign", getter, setter);
    }
    {
        // textBaseline is textAlign's twin: the same shared prototype
        // accessor, DOMString conversion, exact enum strings only
        // (top, hanging, middle, alphabetic, ideographic, bottom),
        // retention on failure, operation-realm errors, and no
        // document-lifetime rejection (Phase 1544).
        const std::string textBaseline_prefix = std::string("Failed to set the 'textBaseline' property on '") + interface_name + "': ";
        JsValue getter = js_make_method("get textBaseline", 0,
            [owner_slot, interface_name](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            return JsValue::make_string(context->text_baseline);
        });
        JsValue setter = js_make_method("set textBaseline", 1,
            [owner_slot, textBaseline_prefix](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            const std::string value = dom_string_value_to_string(args.size() ? args[0] : undefined(), error_prototype, textBaseline_prefix);
            if (value == "top" || value == "hanging" || value == "middle" || value == "alphabetic" || value == "ideographic" || value == "bottom")
                context->text_baseline = value;
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        getter.set_payload_captured({type_error_prototype});
        setter.set_payload_captured({type_error_prototype});
        define_accessor_value(I.proto, "textBaseline", getter, setter);
    }
    {
        // lineCap is a shared prototype accessor like textAlign:
        // brand-checked before any conversion, converting its value as a
        // DOMString with this property's prefix. Only the exact enum
        // strings are taken; anything else is ignored and the previous
        // value retained. Errors carry the operation realm's traced
        // TypeError prototype, so a saved accessor keeps working after
        // its realm ends (Chromium 158, Phase 1580).
        const std::string lineCap_prefix = std::string("Failed to set the 'lineCap' property on '") + interface_name + "': ";
        JsValue getter = js_make_method("get lineCap", 0,
            [owner_slot, interface_name](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            return JsValue::make_string(context->line_cap);
        });
        JsValue setter = js_make_method("set lineCap", 1,
            [owner_slot, lineCap_prefix](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            const std::string value = dom_string_value_to_string(args.size() ? args[0] : undefined(), error_prototype, lineCap_prefix);
            if (value == "butt" || value == "round" || value == "square")
                context->line_cap = value;
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        getter.set_payload_captured({type_error_prototype});
        setter.set_payload_captured({type_error_prototype});
        define_accessor_value(I.proto, "lineCap", getter, setter);
    }
    {
        // lineJoin is lineCap's twin: the same shared prototype accessor,
        // DOMString conversion, exact enum strings only (miter, round,
        // bevel), retention on failure, and operation-realm errors
        // (Phase 1580).
        const std::string lineJoin_prefix = std::string("Failed to set the 'lineJoin' property on '") + interface_name + "': ";
        JsValue getter = js_make_method("get lineJoin", 0,
            [owner_slot, interface_name](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            return JsValue::make_string(context->line_join);
        });
        JsValue setter = js_make_method("set lineJoin", 1,
            [owner_slot, lineJoin_prefix](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            const std::string value = dom_string_value_to_string(args.size() ? args[0] : undefined(), error_prototype, lineJoin_prefix);
            if (value == "miter" || value == "round" || value == "bevel")
                context->line_join = value;
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        getter.set_payload_captured({type_error_prototype});
        setter.set_payload_captured({type_error_prototype});
        define_accessor_value(I.proto, "lineJoin", getter, setter);
    }
    {
        // miterLimit is a shared prototype accessor converting its value
        // as an unrestricted double (the dash conversion above, with this
        // property's prefix). A non-finite or non-positive result is
        // ignored and the previous value retained; an accepted value is
        // narrowed to float with saturation at FLT_MAX, as in Blink, so a
        // tiny positive double can underflow to the stored float 0
        // (Chromium 158, Phase 1580). Errors carry the operation realm's
        // traced TypeError prototype, so a saved accessor keeps working
        // after its realm ends.
        const std::string miterLimit_prefix = std::string("Failed to set the 'miterLimit' property on '") + interface_name + "': ";
        JsValue getter = js_make_method("get miterLimit", 0,
            [owner_slot, interface_name](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            return num(static_cast<double>(context->miter_limit));
        });
        JsValue setter = js_make_method("set miterLimit", 1,
            [owner_slot, miterLimit_prefix](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            const double value = dash_value_to_number(args.size() ? args[0] : undefined(), error_prototype, miterLimit_prefix);
            if (!std::isfinite(value) || value <= 0.0) return undefined();
            const float maximum = std::numeric_limits<float>::max();
            context->miter_limit = value > static_cast<double>(maximum) ? maximum
                : static_cast<float>(value);
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        getter.set_payload_captured({type_error_prototype});
        setter.set_payload_captured({type_error_prototype});
        define_accessor_value(I.proto, "miterLimit", getter, setter);
    }
    {
        // font is a shared prototype accessor like direction: brand-checked
        // before any conversion, converting its value as a DOMString with
        // this property's prefix. The native setter then parses the CSS
        // font shorthand and stores its serialised form; an invalid value
        // is ignored and the previous font retained. Unlike direction and
        // globalAlpha, an HTML context whose document was discarded reads
        // the default font and ignores sets (Chromium's context dies with
        // its document; conversion errors still throw). The lost check
        // follows the coordinate lifetimes' idiom below: after conversion
        // in the setter, since conversion may discard the frame.
        auto font_document_lost = [](const JsValue& receiver) {
            const JsValue* value = slot(receiver, "canvasCoordinateLifetime");
            auto state = value && value->property_cell() ?
                std::dynamic_pointer_cast<CanvasCoordinateLifetime>(value->property_cell()->exotic) : nullptr;
            return state && state->lost;
        };
        const std::string font_prefix = std::string("Failed to set the 'font' property on '") + interface_name + "': ";
        JsValue getter = js_make_method("get font", 0,
            [owner_slot, interface_name, offscreen, font_document_lost](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            if (!offscreen && font_document_lost(receiver))
                return JsValue::make_string("10px sans-serif");
            return JsValue::make_string(context->font);
        });
        JsValue setter = js_make_method("set font", 1,
            [owner_slot, font_prefix, offscreen, font_document_lost](Args args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            const std::string value = dom_string_value_to_string(args.size() ? args[0] : undefined(), error_prototype, font_prefix);
            if (!offscreen && font_document_lost(receiver)) return undefined();
            context->set_font(value);
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        getter.set_payload_captured({type_error_prototype});
        setter.set_payload_captured({type_error_prototype});
        define_accessor_value(I.proto, "font", getter, setter);
    }
    {
        // reset() is a shared prototype operation on both interfaces, not the
        // captured-owner own function the HTML association used to install:
        // it acts on the actual receiver (brand-checked) and then resyncs the
        // legacy own state mirrors, exactly as the installed closure did for
        // HTML contexts. It needs no native Realm and is not stopped by HTML
        // document loss: Chromium still resets a removed frame's retained
        // contexts, clearing bitmap, path, stack and state.
        JsValue operation = js_make_method("reset", 0,
            [owner_slot, interface_name, offscreen](Args) {
            const JsValue receiver = JsValue::current_this();
            JsObject* error_prototype = JsValue::current_captured()[0].property_cell();
            auto context = receiver.canvas_context();
            if (!context || !slot(receiver, owner_slot))
                js_throw_type_error("Illegal invocation", error_prototype);
            context->reset();
            JsValue self = receiver;
            if (offscreen) sync_canvas_2d_reset_properties(self, *context);
            else reset_html_canvas_mirrors(self, *context);
            return undefined();
        });
        const JsValue type_error_prototype = JsValue::make_object(
            I.realm.intrinsics->error_protos[static_cast<int>(JsErrorKind::TypeError)]);
        operation.set_payload_captured({type_error_prototype});
        define_method_value(I.proto, "reset", std::move(operation));
    }
    I.method("measureText", 1, [owner_slot, interface_name](Realm& r, Args args) {
        return canvas_measure_text(r, args, owner_slot, interface_name);
    });
    I.method("createPattern", 2, [owner_slot, interface_name](Realm& r, Args args) {
        return canvas_create_pattern(r, args, owner_slot, interface_name);
    });
    for (const auto& [name, length] : {std::pair{"createLinearGradient", 4},
                                     std::pair{"createRadialGradient", 6},
                                     std::pair{"createConicGradient", 3}}) {
        I.method(name, length, [owner_slot, interface_name, name, length](Realm& r, Args args) {
            return canvas_create_gradient(r, args, owner_slot, interface_name, name, length);
        });
    }
}

void associate_canvas_2d(Realm& realm, const JsValue& context, const JsValue& canvas, bool offscreen) {
    js_set_prototype(context.property_cell(), realm.proto(offscreen ?
        "OffscreenCanvasRenderingContext2D" : "CanvasRenderingContext2D"));
    set_slot(context, offscreen ? "offscreen2dCanvas" : "html2dCanvas", canvas);
    if (!offscreen) {
        auto state = std::make_shared<CanvasCoordinateLifetime>();
        auto element = element_of(canvas);
        state->canvas = element;
        if (auto document = element ? element->owner_document() : nullptr)
            state->lost = document->has_window() && !browsing_realm_of(*document);
        if (state->lost && context.canvas_context()) context.canvas_context()->discard_html_document();
        JsValue value = JsValue::make_object();
        value.object_val->exotic = state;
        set_slot(context, "canvasCoordinateLifetime", value);
        std::erase_if(canvas_coordinate_lifetimes, [](const auto& entry) { return entry.expired(); });
        canvas_coordinate_lifetimes.push_back(state);
    }
    set_slot(context, "canvasGradientPrototype", realm.ctor("CanvasGradient").get_property("prototype"));
    set_slot(context, "textMetricsPrototype", realm.ctor("TextMetrics").get_property("prototype"));
    JsIntrinsics& intrinsics = realm.intrinsics ? *realm.intrinsics : JsIntrinsics::get();
    set_slot(context, "lineDashArrayPrototype", JsValue::make_object(intrinsics.array_proto));
    // The renderer's standalone JS bridge still supplies its legacy methods;
    // DOM contexts expose only the realm's shared operations, never those
    // captured-owner closures. Do not disturb other legacy context members.
    for (const char* name : {"createLinearGradient", "createRadialGradient", "createConicGradient", "measureText", "getLineDash", "setLineDash", "lineDashOffset", "globalAlpha", "imageSmoothingEnabled", "imageSmoothingQuality", "direction", "font", "reset", "beginPath", "closePath", "moveTo", "lineTo", "rect", "bezierCurveTo", "quadraticCurveTo", "arc", "arcTo", "ellipse", "roundRect", "save", "restore", "textAlign", "textBaseline", "lineCap", "lineJoin", "miterLimit", "shadowColor", "shadowBlur", "shadowOffsetX", "shadowOffsetY"})
        context.property_cell()->properties.erase(name);
    if (!offscreen) {
        // These four attributes are now prototype members (save/restore are
        // erased above for both interfaces). The other legacy members
        // remain untouched in this bounded repair.
        for (const char* name : {"fillStyle", "strokeStyle", "lineWidth", "globalCompositeOperation"})
            context.property_cell()->properties.erase(name);
        initialize_html_canvas_mirrors(context, *context.canvas_context());
    }
}

void setup_canvas(Iface& I) {
    ElementMembers<&is_canvas> C(I);
    for (const char* name : {"width", "height"}) {
        const std::string attribute = name;
        const unsigned long fallback = attribute == "width" ? 300 : 150;
        C.accessor(name,
            [attribute, fallback](Realm&, Element& el) {
                unsigned long value = 0;
                const std::string* text = el.attribute(attribute);
                return num(static_cast<double>(text && parse_html_non_negative_integer(*text, value) ? value : fallback));
            },
            [attribute](Realm& r, Element& el, const JsValue& value) {
                // Any number may be assigned; one that does not fit an int
                // is brought into range first. A size the canvas cannot have
                // is kept as its size and leaves it blank (RasterBudget.hpp).
                // Updating the content attribute routes through
                // `note_canvas_attribute_changed` to resize the bitmap and
                // reset any 2D rendering context (HTML §4.12.5.1.1).
                const double asked = to_double(value);
                const int size = asked >= 1.0 ? static_cast<int>(std::min(asked, 2147483647.0)) : 0;
                el.set_attribute(attribute, std::to_string(size));
                if (Realm* own = realm_if_any(el); !own || !own->alive) {
                    reset_canvas_for_attribute_change(r, el);
                }
            });
    }
    C.method("getContext", 1, [](Realm& r, Element& el, Args args) {
        require_args(args, 1, "HTMLCanvasElement.getContext");
        const std::string type = normalize_canvas_context_type(to_str(args[0]));
        if (type.empty()) return null();
        JsValue wrapper = wrap(r, el);
        if (const JsValue* locked = slot(wrapper, "contextKind")) {
            if (to_str(*locked) != type) return null();
        }
        auto backing = el.get_or_create_canvas_context_2d();
        if (!backing) return null();
        set_slot(wrapper, "contextKind", str(type));
        if (type == "2d") {
            return cached(wrapper, "context2d", [&]() {
                // `direction: "inherit"` walks the element's ancestors for a
                // `dir`, so the context is told which element it belongs to.
                backing->set_owner_element(el.shared_from_this());
                JsValue object = backing->to_js_value(backing);
                associate_canvas_2d(r, object, wrapper, false);
                // ImageData needs a realm, so the three methods that speak it are
                // added here rather than in Canvas2D.cpp.
                install_image_data_methods(r, object, backing);
                install_draw_image(r, object, backing);
                return object;
            });
        }
        const bool is_gl2 = (type == "webgl2");
        return cached(wrapper, is_gl2 ? "contextWebGL2" : "contextWebGL", [&]() {
            auto st = std::make_shared<WebGLContextState>();
            st->ctx = std::make_shared<WebGLContext>(backing, is_gl2);
            JsValue gl = r.make(is_gl2 ? "WebGL2RenderingContext" : "WebGLRenderingContext", st);
            set_slot(gl, "canvas", wrapper);
            return gl;
        });
    });
    C.method("toDataURL", 0, [](Realm&, Element& el, Args args) { return canvas_to_data_url(el, args); });
    C.method("toBlob", 1, [](Realm& r, Element& el, Args args) { return canvas_to_blob(r, el, args); });
}

void setup_media(Iface& I) {
    ElementMembers<&is_media> M(I);
    reflect(I, "s:preload b:autoplay b:loop b:controls b:defaultMuted:muted s:crossOrigin:crossorigin");
    M.accessor("src",
        [](Realm& r, Element& el) {
            const std::string raw = el.get_attribute("src");
            if (raw.empty()) return str("");
            return str(resolve_url(r, el, raw));
        },
        [](Realm& r, Element& el, const JsValue& value) {
            el.set_attribute("src", to_str(value));
            media_sync_source(r, el, true);
        });
    I.constant("NETWORK_EMPTY", 0);
    I.constant("NETWORK_IDLE", 1);
    I.constant("NETWORK_LOADING", 2);
    I.constant("NETWORK_NO_SOURCE", 3);
    I.constant("HAVE_NOTHING", 0);
    I.constant("HAVE_METADATA", 1);
    I.constant("HAVE_CURRENT_DATA", 2);
    I.constant("HAVE_FUTURE_DATA", 3);
    I.constant("HAVE_ENOUGH_DATA", 4);
    M.getter("currentSrc", [](Realm& r, Element& el) {
        media_sync_source(r, el);
        return str(media_slot_string(wrap(r, el), "mediaCurrentSrc"));
    });
    M.getter("paused", [](Realm&, Element& el) {
        return boolean(el.is_media_paused());
    });
    M.getter("ended", [](Realm& r, Element& el) {
        return boolean(media_slot_bool(wrap(r, el), "mediaEnded", false));
    });
    M.getter("duration", [](Realm& r, Element& el) {
        media_sync_source(r, el);
        return num(media_slot_number(wrap(r, el), "mediaDuration", std::numeric_limits<double>::quiet_NaN()));
    });
    M.getter("readyState", [](Realm& r, Element& el) {
        media_sync_source(r, el);
        return num(media_slot_number(wrap(r, el), "mediaReadyState", 0.0));
    });
    M.getter("networkState", [](Realm& r, Element& el) {
        media_sync_source(r, el);
        return num(media_slot_number(wrap(r, el), "mediaNetworkState", 0.0));
    });
    M.getter("error", [](Realm& r, Element& el) {
        media_sync_source(r, el);
        JsValue w = wrap(r, el);
        const int code = static_cast<int>(media_slot_number(w, "mediaErrorCode", 0.0));
        if (code == 0) return null();
        return make_media_error(r, code, media_slot_string(w, "mediaErrorMsg"));
    });
    M.getter("buffered", [](Realm& r, Element& el) {
        media_sync_source(r, el);
        const double dur = media_slot_number(wrap(r, el), "mediaDuration", std::numeric_limits<double>::quiet_NaN());
        if (std::isfinite(dur) && dur > 0.0) return make_time_ranges(r, {{0.0, dur}});
        return make_time_ranges(r);
    });
    M.getter("seekable", [](Realm& r, Element& el) {
        media_sync_source(r, el);
        const double dur = media_slot_number(wrap(r, el), "mediaDuration", std::numeric_limits<double>::quiet_NaN());
        if (std::isfinite(dur) && dur > 0.0) return make_time_ranges(r, {{0.0, dur}});
        return make_time_ranges(r);
    });
    M.getter("played", [](Realm& r, Element&) { return make_time_ranges(r); });
    M.accessor("currentTime",
        [](Realm& r, Element& el) { return num(media_slot_number(wrap(r, el), "mediaCurrentTime", 0.0)); },
        [](Realm& r, Element& el, const JsValue& value) {
            const double asked = media_finite_double(r, value, "currentTime");
            media_slot_set_number(wrap(r, el), "mediaCurrentTime", asked);
        });
    M.accessor("volume",
        [](Realm& r, Element& el) { return num(media_slot_number(wrap(r, el), "mediaVolume", 1.0)); },
        [](Realm& r, Element& el, const JsValue& value) {
            const double asked = media_finite_double(r, value, "volume");
            if (asked < 0.0 || asked > 1.0) {
                throw_dom(r, "IndexSizeError",
                          "Failed to set the 'volume' property on 'HTMLMediaElement': "
                          "The provided double value is outside the range [0, 1].");
            }
            media_slot_set_number(wrap(r, el), "mediaVolume", asked);
        });
    // `muted` is the live state and does not touch the `muted` content
    // attribute (`defaultMuted` reflects that, per HTML §4.8.11.3).
    M.accessor("muted",
        [](Realm&, Element& el) { return boolean(el.is_media_muted()); },
        [](Realm&, Element& el, const JsValue& value) {
            el.set_media_muted(to_bool(value));
        });
    M.accessor("playbackRate",
        [](Realm& r, Element& el) { return num(media_slot_number(wrap(r, el), "mediaPlaybackRate", 1.0)); },
        [](Realm& r, Element& el, const JsValue& value) {
            const double asked = media_finite_double(r, value, "playbackRate");
            media_slot_set_number(wrap(r, el), "mediaPlaybackRate", asked);
        });
    M.method("pause", 0, [](Realm&, Element& el, Args) {
        el.set_media_paused(true);
        return undefined();
    });
    M.method("load", 0, [](Realm& r, Element& el, Args) {
        JsValue w = wrap(r, el);
        el.set_media_paused(true);
        media_slot_set_bool(w, "mediaEnded", false);
        media_slot_set_number(w, "mediaCurrentTime", 0.0);
        media_sync_source(r, el, true);
        return undefined();
    });
    M.method("play", 0, [](Realm& r, Element& el, Args) {
        media_sync_source(r, el);
        JsValue promise = r.window.is_object() ? r.window.get_property("Promise") : JsValue();
        if (!promise.is_function()) return undefined();
        JsValue w = wrap(r, el);
        if (media_slot_number(w, "mediaReadyState", 0.0) >= 1.0) {
            el.set_media_paused(false);
            media_slot_set_bool(w, "mediaEnded", false);
            return js_call(promise.get_property("resolve"), promise, {undefined()});
        }
        JsValue err = make_dom_exception(r, "NotSupportedError",
                                         "The element has no supported sources.");
        return js_call(promise.get_property("reject"), promise, {err});
    });
    M.method("canPlayType", 1, [](Realm&, Element&, Args args) {
        if (js_arg(args, 0).is_undefined()) return str("");
        return str(can_play_type(to_str(js_arg(args, 0))));
    });
}

struct OffscreenCanvasState : JsExotic {
    int width = 0;
    int height = 0;
    std::string context_kind;
    decltype(std::declval<Element>().get_or_create_canvas_context_2d()) context;
    JsValue context_obj = JsValue::make_undefined();
    void trace(Heap& heap) override { heap.mark_value(context_obj); }
};

// The factory is shared by all contexts of an interface and retains neither
// a context nor a source. Brand and argument conversion precede image usability;
// in particular an invalid source never invokes repetition's authored ToString.
JsValue canvas_create_pattern(Realm& r, Args args, const char* owner_slot,
                              const char* interface_name) {
    const JsValue receiver = JsValue::current_this();
    auto context = receiver.canvas_context();
    if (!context || !slot(receiver, owner_slot)) throw_illegal_invocation(interface_name);
    require_args(args, 2, "CanvasRenderingContext2D.createPattern");
    const JsValue& source_value = args[0];
    auto element = element_of(source_value);
    // CanvasImageSource conversion is a native element identity check: an
    // SVG/MathML/custom-namespace element called canvas or img is not one.
    const bool canvas = element && is_html_element(*element, "canvas");
    const bool image = element && (is_html_element(*element, "img") ||
        (is_svg_node(*element) && element->tag_name() == "image"));
    auto* offscreen = state_of<OffscreenCanvasState>(source_value);
    auto* bitmap = state_of<ImageBitmapState>(source_value);
    if (!canvas && !image && !offscreen && !bitmap)
        js_throw_type_error("createPattern: parameter 1 is not a supported image source.");
    // [LegacyNullToEmptyString] DOMString. Missing is not explicit undefined:
    // the required argument check above throws, while undefined spells itself.
    std::string repetition = (args[1].is_nullish() && !args[1].is_undefined()) ? "" : to_str(args[1]);
    if (repetition.empty()) repetition = "repeat";

    DrawSource source;
    DrawSourceKind kind = DrawSourceKind::Unusable;
    if (offscreen) {
        if (offscreen->width <= 0 || offscreen->height <= 0 ||
            !RasterBudget::allows(offscreen->width, offscreen->height))
            throw_dom(r, "InvalidStateError", "createPattern: the source canvas has no bitmap.");
        if (offscreen->context) {
            source.pixels = offscreen->context->image_data();
            source.origin_clean = offscreen->context->origin_clean();
        } else {
            source.pixels = std::make_shared<ImageData>();
            source.pixels->width = offscreen->width;
            source.pixels->height = offscreen->height;
            source.pixels->pixels.assign(static_cast<size_t>(offscreen->width) * offscreen->height, 0);
        }
        kind = DrawSourceKind::Ready;
    } else {
        // Zero-size HTML canvases have a clamped native backing store. Check
        // their real dimensions, not that storage, before accepting the tile.
        if (canvas) {
            for (const char* name : {"width", "height"}) {
                unsigned long dimension = 0;
                if (const std::string* text = element->attribute(name);
                    text && parse_html_non_negative_integer(*text, dimension) && dimension == 0)
                    throw_dom(r, "InvalidStateError", "createPattern: the source canvas has zero size.");
            }
        }
        if (bitmap && bitmap->closed)
            throw_dom(r, "InvalidStateError", "createPattern: the source bitmap is detached.");
        kind = draw_source_from(source_value, source);
        if (canvas && kind != DrawSourceKind::Ready)
            throw_dom(r, "InvalidStateError", "createPattern: the source canvas has no bitmap.");
    }
    // Detached/zero-size usability errors precede this check; an unloaded img
    // still converts and validates repetition before returning null.
    if (repetition != "repeat" && repetition != "repeat-x" && repetition != "repeat-y" &&
        repetition != "no-repeat")
        throw_dom(r, "SyntaxError", "createPattern: invalid repetition.");
    if (kind != DrawSourceKind::Ready || !source.pixels) return null();
    auto pattern = context->create_pattern(source.pixels, repetition);
    if (!pattern) return null();
    pattern->origin_clean = source.origin_clean;
    JsValue object = r.make("CanvasPattern", std::make_shared<CanvasPatternState>());
    object.set_canvas_pattern_value(pattern);
    return object;
}

int clamp_offscreen_dim(const JsValue& value) {
    const double asked = to_double(value);
    return asked >= 1.0 ? static_cast<int>(std::min(asked, 2147483647.0)) : 0;
}

JsValue construct_offscreen_canvas(Realm& r, const InterfaceDef&, Args args, const JsValue* derived) {
    require_args(args, 2, "OffscreenCanvas");
    auto state = std::make_shared<OffscreenCanvasState>();
    state->width = clamp_offscreen_dim(args[0]);
    state->height = clamp_offscreen_dim(args[1]);
    return r.make("OffscreenCanvas", state, derived);
}

void setup_offscreen_canvas(Iface& I) {
    auto reset_offscreen = [](OffscreenCanvasState& st) {
        if (!st.context) return;
        st.context->resize(std::max(st.width, 1), std::max(st.height, 1));
        if (st.context_kind == "2d") {
            st.context->reset_drawing_state();
            if (st.context_obj.is_object_like()) {
                sync_canvas_2d_reset_properties(st.context_obj, *st.context);
                if (auto mirrors = std::dynamic_pointer_cast<OffscreenPaintMirrors>(
                        st.context_obj.property_cell()->exotic)) {
                    mirrors->saved.clear();
                    mirrors->author_defined.fill(false);
                }
            }
        }
    };
    I.accessor("width",
        [](Realm&) { return num(static_cast<double>(this_state<OffscreenCanvasState>("OffscreenCanvas").width)); },
        [reset_offscreen](Realm&, const JsValue& val) {
            auto& st = this_state<OffscreenCanvasState>("OffscreenCanvas");
            st.width = clamp_offscreen_dim(val);
            reset_offscreen(st);
        });
    I.accessor("height",
        [](Realm&) { return num(static_cast<double>(this_state<OffscreenCanvasState>("OffscreenCanvas").height)); },
        [reset_offscreen](Realm&, const JsValue& val) {
            auto& st = this_state<OffscreenCanvasState>("OffscreenCanvas");
            st.height = clamp_offscreen_dim(val);
            reset_offscreen(st);
        });
    I.method("getContext", 1, [](Realm& r, Args args) {
        require_args(args, 1, "OffscreenCanvas.getContext");
        auto& st = this_state<OffscreenCanvasState>("OffscreenCanvas");
        // OffscreenRenderingContextType is a Web IDL enum, unlike the
        // DOMString accepted by HTMLCanvasElement.getContext. Conversion is
        // case-sensitive and happens even after a context has been selected.
        const std::string type = to_str(args[0]);
        if (type != "2d" && type != "webgl" && type != "webgl2" &&
            type != "bitmaprenderer" && type != "webgpu") {
            js_throw_type_error("Failed to execute 'getContext' on 'OffscreenCanvas': The provided value '" +
                                type + "' is not a valid enum value of type OffscreenRenderingContextType.");
        }
        // These enum members are valid but their interfaces are not provided;
        // refusing one must not reserve a rendering context for the canvas.
        if (type == "bitmaprenderer" || type == "webgpu") return null();
        if (!st.context_kind.empty() && st.context_kind != type) return null();
        if (!st.context) {
            using CtxPtr = decltype(st.context);
            st.context = std::make_shared<CtxPtr::element_type>(std::max(st.width, 1), std::max(st.height, 1));
            st.context_kind = type;
            if (type == "2d") {
                JsValue object = st.context->to_js_value(st.context);
                associate_canvas_2d(r, object, JsValue::current_this(), true);
                install_image_data_methods(r, object, st.context);
                install_draw_image(r, object, st.context);
                initialize_offscreen_paint_mirrors(object);
                st.context_obj = object;
            } else {
                const bool is_gl2 = (type == "webgl2");
                auto gl_st = std::make_shared<WebGLContextState>();
                gl_st->ctx = std::make_shared<WebGLContext>(st.context, is_gl2);
                JsValue gl = r.make(is_gl2 ? "WebGL2RenderingContext" : "WebGLRenderingContext", gl_st);
                set_slot(gl, "canvas", JsValue::current_this());
                st.context_obj = gl;
            }
        }
        return st.context_obj;
    });
    I.method("convertToBlob", 0, [](Realm& r, Args args) {
        auto& st = this_state<OffscreenCanvasState>("OffscreenCanvas");
        if (!args.empty() && args[0].is_object_like()) {
            JsValue t = args[0].get_property("type");
            if (!t.is_undefined()) (void)to_str(t);
        }
        // OffscreenCanvas is exposed in both Window and worker realms. Promise
        // is a realm-global dependency, not a Window dependency.
        JsValue promise = realm_global_binding(r, "Promise");
        auto reject_with = [&](const std::string& name, const std::string& msg) {
            JsValue err = make_dom_exception(r, name, msg);
            if (promise.is_function()) return js_call(promise.get_property("reject"), promise, {err});
            return undefined();
        };
        if (st.width <= 0 || st.height <= 0 ||
            !RasterBudget::allows(static_cast<std::int64_t>(st.width), static_cast<std::int64_t>(st.height))) {
            return reject_with("IndexSizeError", "OffscreenCanvas.convertToBlob: canvas has invalid or over-budget dimensions.");
        }
        // HTML requires a rendering context before encoding. Dimension
        // validation comes first: a zero-sized fresh canvas rejects with
        // IndexSizeError, not InvalidStateError.
        if (!st.context) {
            return reject_with("InvalidStateError", "OffscreenCanvas.convertToBlob: canvas has no rendering context.");
        }
        std::shared_ptr<ImageData> bitmap = st.context->image_data();
        if (!bitmap || bitmap->width != st.width || bitmap->height != st.height) {
            return reject_with("IndexSizeError", "OffscreenCanvas.convertToBlob: backing store size mismatch.");
        }
        std::vector<uint8_t> png;
        if (!ImageDecoder::encode_png(*bitmap, png)) {
            return reject_with("EncodingError", "OffscreenCanvas.convertToBlob: PNG encoding failed.");
        }
        JsValue blob = make_blob(r, std::string(reinterpret_cast<const char*>(png.data()), png.size()), "image/png");
        if (promise.is_function()) return js_call(promise.get_property("resolve"), promise, {blob});
        return undefined();
    });
    I.method("transferToImageBitmap", 0, [](Realm& r, Args) {
        auto& st = this_state<OffscreenCanvasState>("OffscreenCanvas");
        if (st.width <= 0 || st.height <= 0 ||
            !RasterBudget::allows(static_cast<std::int64_t>(st.width), static_cast<std::int64_t>(st.height))) {
            throw_dom(r, "InvalidStateError",
                      "OffscreenCanvas.transferToImageBitmap: canvas has invalid or over-budget dimensions.");
        }
        std::vector<uint32_t> pixels;
        if (st.context) {
            if (auto img = st.context->image_data(); img && img->is_valid()) {
                pixels = img->pixels;
            }
            st.context->resize(std::max(st.width, 1), std::max(st.height, 1));
        } else {
            pixels.assign(static_cast<std::size_t>(st.width) * static_cast<std::size_t>(st.height), 0);
        }
        return make_image_bitmap(r, st.width, st.height, std::move(pixels));
    });
}

// ---------------------------------------------------------------------------
// Tables
// ---------------------------------------------------------------------------

std::shared_ptr<Element> make_html(Realm& r, Node& context, const char* tag) {
    auto document = document_of(r, context);
    auto element = std::make_shared<Element>(tag);
    if (document) element->set_owner_document(document);
    return element;
}

std::shared_ptr<Element> first_child_tagged(const Node& parent, const char* tag) {
    for (const auto& child : parent.children()) {
        if (is_html_element(*child, tag)) return std::static_pointer_cast<Element>(child);
    }
    return nullptr;
}

// The rows of a table in the order `rows` gives them: those of the head
// sections, then the body ones and the table's own, then the foot ones.
void table_rows(Node& table, NodeVector& out) {
    for (const auto& child : table.children()) {
        if (!is_html_element(*child, "thead")) continue;
        for (const auto& row : child->children()) {
            if (is_html_element(*row, "tr")) out.push_back(row);
        }
    }
    for (const auto& child : table.children()) {
        if (is_html_element(*child, "tr")) out.push_back(child);
        else if (is_html_element(*child, "tbody")) {
            for (const auto& row : child->children()) {
                if (is_html_element(*row, "tr")) out.push_back(row);
            }
        }
    }
    for (const auto& child : table.children()) {
        if (!is_html_element(*child, "tfoot")) continue;
        for (const auto& row : child->children()) {
            if (is_html_element(*row, "tr")) out.push_back(row);
        }
    }
}

void child_rows(Node& section, NodeVector& out) {
    for (const auto& child : section.children()) {
        if (is_html_element(*child, "tr")) out.push_back(child);
    }
}

void row_cells(Node& row, NodeVector& out) {
    for (const auto& child : row.children()) {
        if (is_table_cell(*child)) out.push_back(child);
    }
}

long index_argument(Realm& r, Args args, std::size_t count, const char* what) {
    const long index = js_arg(args, 0).is_undefined() ? -1 : to_long(args[0]);
    if (index < -1 || index > static_cast<long>(count)) {
        throw_dom(r, "IndexSizeError", std::string(what) + ": the index " + std::to_string(index) + " is out of range.");
    }
    return index;
}

void set_table_part(Realm& r, Element& table, const char* tag, const JsValue& value) {
    Node* node = value.is_nullish() ? nullptr : node_ptr(value);
    if (!value.is_nullish() && (!node || !is_html_element(*node, tag))) {
        js_throw_type_error(std::string("The value provided is not a '") + tag + "' element.");
    }
    if (auto existing = first_child_tagged(table, tag)) table.remove_child(existing);
    if (!node) return;
    auto keep = node->shared_from_this();
    const std::string which = tag;
    std::shared_ptr<Node> reference;
    if (which == "caption") {
        reference = table.first_child();
    } else if (which == "thead") {
        for (const auto& child : table.children()) {
            if (!is_html_element(*child, "caption") && !is_html_element(*child, "colgroup")) {
                reference = child;
                break;
            }
        }
    }
    pre_insert(r, table, keep, reference.get());
}

JsValue create_table_part(Realm& r, Element& table, const char* tag) {
    if (auto existing = first_child_tagged(table, tag)) return wrap(r, existing);
    auto made = make_html(r, table, tag);
    set_table_part(r, table, tag, wrap(r, made));
    return wrap(r, made);
}

void setup_table(Iface& I) {
    ElementMembers<&is_table> T(I);
    T.accessor("caption",
        [](Realm& r, Element& el) { return wrap(r, first_child_tagged(el, "caption")); },
        [](Realm& r, Element& el, const JsValue& value) { set_table_part(r, el, "caption", value); });
    T.accessor("tHead",
        [](Realm& r, Element& el) { return wrap(r, first_child_tagged(el, "thead")); },
        [](Realm& r, Element& el, const JsValue& value) { set_table_part(r, el, "thead", value); });
    T.accessor("tFoot",
        [](Realm& r, Element& el) { return wrap(r, first_child_tagged(el, "tfoot")); },
        [](Realm& r, Element& el, const JsValue& value) { set_table_part(r, el, "tfoot", value); });
    T.method("createCaption", 0, [](Realm& r, Element& el, Args) { return create_table_part(r, el, "caption"); });
    T.method("createTHead", 0, [](Realm& r, Element& el, Args) { return create_table_part(r, el, "thead"); });
    T.method("createTFoot", 0, [](Realm& r, Element& el, Args) { return create_table_part(r, el, "tfoot"); });
    T.method("deleteCaption", 0, [](Realm&, Element& el, Args) {
        if (auto existing = first_child_tagged(el, "caption")) el.remove_child(existing);
        return undefined();
    });
    T.method("deleteTHead", 0, [](Realm&, Element& el, Args) {
        if (auto existing = first_child_tagged(el, "thead")) el.remove_child(existing);
        return undefined();
    });
    T.method("deleteTFoot", 0, [](Realm&, Element& el, Args) {
        if (auto existing = first_child_tagged(el, "tfoot")) el.remove_child(existing);
        return undefined();
    });
    T.method("createTBody", 0, [](Realm& r, Element& el, Args) {
        auto body = make_html(r, el, "tbody");
        std::shared_ptr<Node> last_body;
        for (const auto& child : el.children()) {
            if (is_html_element(*child, "tbody")) last_body = child;
        }
        auto reference = last_body ? last_body->next_sibling() : nullptr;
        pre_insert(r, el, body, reference.get());
        return wrap(r, body);
    });
    T.getter("tBodies", [](Realm& r, Element& el) {
        auto root = el.shared_from_this();
        return cached(wrap(r, el), "tBodies", [&]() {
            return make_live_list(r, "HTMLCollection", root, [](Node& table, NodeVector& out) {
                for (const auto& child : table.children()) {
                    if (is_html_element(*child, "tbody")) out.push_back(child);
                }
            });
        });
    });
    T.getter("rows", [](Realm& r, Element& el) {
        auto root = el.shared_from_this();
        return cached(wrap(r, el), "rows", [&]() { return make_live_list(r, "HTMLCollection", root, &table_rows); });
    });
    T.method("insertRow", 0, [](Realm& r, Element& el, Args args) {
        NodeVector rows;
        table_rows(el, rows);
        const long index = index_argument(r, args, rows.size(), "insertRow");
        auto row = make_html(r, el, "tr");
        if (rows.empty()) {
            // No rows yet: the row goes into the last body, made if needed.
            std::shared_ptr<Node> body;
            for (const auto& child : el.children()) {
                if (is_html_element(*child, "tbody")) body = child;
            }
            if (!body) {
                body = make_html(r, el, "tbody");
                el.append_child(body);
            }
            body->append_child(row);
        } else if (index == -1 || index == static_cast<long>(rows.size())) {
            rows.back()->parent()->append_child(row);
        } else {
            auto before = rows[static_cast<std::size_t>(index)];
            before->parent()->insert_before(row, before);
        }
        return wrap(r, row);
    });
    T.method("deleteRow", 1, [](Realm& r, Element& el, Args args) {
        NodeVector rows;
        table_rows(el, rows);
        long index = to_long(js_arg(args, 0));
        if (index < -1 || index >= static_cast<long>(rows.size())) {
            throw_dom(r, "IndexSizeError", "deleteRow: the index " + std::to_string(index) + " is out of range.");
        }
        if (index == -1) {
            if (rows.empty()) return undefined();
            index = static_cast<long>(rows.size()) - 1;
        }
        auto row = rows[static_cast<std::size_t>(index)];
        row->parent()->remove_child(row);
        return undefined();
    });
    reflect(I, "s:border s:align s:frame s:rules s:summary s:width s:bgColor:bgcolor s:cellPadding:cellpadding "
               "s:cellSpacing:cellspacing");
}

void setup_table_section(Iface& I) {
    ElementMembers<&is_table_section> S(I);
    S.getter("rows", [](Realm& r, Element& el) {
        auto root = el.shared_from_this();
        return cached(wrap(r, el), "rows", [&]() { return make_live_list(r, "HTMLCollection", root, &child_rows); });
    });
    S.method("insertRow", 0, [](Realm& r, Element& el, Args args) {
        NodeVector rows;
        child_rows(el, rows);
        const long index = index_argument(r, args, rows.size(), "insertRow");
        auto row = make_html(r, el, "tr");
        if (index == -1 || index == static_cast<long>(rows.size())) el.append_child(row);
        else el.insert_before(row, rows[static_cast<std::size_t>(index)]);
        return wrap(r, row);
    });
    S.method("deleteRow", 1, [](Realm& r, Element& el, Args args) {
        NodeVector rows;
        child_rows(el, rows);
        long index = to_long(js_arg(args, 0));
        if (index < -1 || index >= static_cast<long>(rows.size())) {
            throw_dom(r, "IndexSizeError", "deleteRow: the index " + std::to_string(index) + " is out of range.");
        }
        if (index == -1) {
            if (rows.empty()) return undefined();
            index = static_cast<long>(rows.size()) - 1;
        }
        el.remove_child(rows[static_cast<std::size_t>(index)]);
        return undefined();
    });
    reflect(I, "s:align s:ch:char s:chOff:charoff s:vAlign:valign");
}

void setup_table_row(Iface& I) {
    ElementMembers<&is_row> R(I);
    R.getter("cells", [](Realm& r, Element& el) {
        auto root = el.shared_from_this();
        return cached(wrap(r, el), "cells", [&]() { return make_live_list(r, "HTMLCollection", root, &row_cells); });
    });
    R.getter("rowIndex", [](Realm&, Element& el) {
        std::shared_ptr<Node> table = el.parent();
        if (table && is_table_section(*table)) table = table->parent();
        if (!table || !is_html_element(*table, "table")) return num(-1);
        NodeVector rows;
        table_rows(*table, rows);
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].get() == &el) return num(static_cast<double>(i));
        }
        return num(-1);
    });
    R.getter("sectionRowIndex", [](Realm&, Element& el) {
        auto parent = el.parent();
        if (!parent) return num(-1);
        NodeVector rows;
        child_rows(*parent, rows);
        for (std::size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].get() == &el) return num(static_cast<double>(i));
        }
        return num(-1);
    });
    R.method("insertCell", 0, [](Realm& r, Element& el, Args args) {
        NodeVector cells;
        row_cells(el, cells);
        const long index = index_argument(r, args, cells.size(), "insertCell");
        auto cell = make_html(r, el, "td");
        if (index == -1 || index == static_cast<long>(cells.size())) el.append_child(cell);
        else el.insert_before(cell, cells[static_cast<std::size_t>(index)]);
        return wrap(r, cell);
    });
    R.method("deleteCell", 1, [](Realm& r, Element& el, Args args) {
        NodeVector cells;
        row_cells(el, cells);
        long index = to_long(js_arg(args, 0));
        if (index < -1 || index >= static_cast<long>(cells.size())) {
            throw_dom(r, "IndexSizeError", "deleteCell: the index " + std::to_string(index) + " is out of range.");
        }
        if (index == -1) {
            if (cells.empty()) return undefined();
            index = static_cast<long>(cells.size()) - 1;
        }
        el.remove_child(cells[static_cast<std::size_t>(index)]);
        return undefined();
    });
    reflect(I, "s:align s:bgColor:bgcolor s:ch:char s:chOff:charoff s:vAlign:valign");
}

void setup_table_cell(Iface& I) {
    ElementMembers<&is_table_cell> C(I);
    C.getter("cellIndex", [](Realm&, Element& el) {
        auto row = el.parent();
        if (!row || !is_html_element(*row, "tr")) return num(-1);
        NodeVector cells;
        row_cells(*row, cells);
        for (std::size_t i = 0; i < cells.size(); ++i) {
            if (cells[i].get() == &el) return num(static_cast<double>(i));
        }
        return num(-1);
    });
    C.accessor("colSpan",
        [](Realm&, Element& el) {
            unsigned long value = 0;
            const std::string* text = el.attribute("colspan");
            if (!text || !parse_html_non_negative_integer(*text, value) || value == 0) return num(1);
            return num(static_cast<double>(std::min(value, 1000ul)));
        },
        [](Realm&, Element& el, const JsValue& value) { el.set_attribute("colspan", std::to_string(to_ulong(value))); });
    C.accessor("rowSpan",
        [](Realm&, Element& el) {
            unsigned long value = 0;
            const std::string* text = el.attribute("rowspan");
            if (!text || !parse_html_non_negative_integer(*text, value)) return num(1);
            return num(static_cast<double>(std::min(value, 65534ul)));
        },
        [](Realm&, Element& el, const JsValue& value) { el.set_attribute("rowspan", std::to_string(to_ulong(value))); });
    reflect(I, "s:headers s:scope s:abbr s:align s:axis s:height s:width s:ch:char s:chOff:charoff b:noWrap:nowrap "
               "s:vAlign:valign s:bgColor:bgcolor");
}

// ---------------------------------------------------------------------------
// Templates, slots, dialogs, details
// ---------------------------------------------------------------------------

void setup_template(Iface& I) {
    ElementMembers<&is_template> T(I);
    T.getter("content", [](Realm& r, Element& el) {
        if (!el.template_contents()) {
            auto contents = std::make_shared<Node>(NodeType::DocumentFragment);
            if (auto document = document_of(r, el)) contents->set_owner_document(document->template_document());
            el.set_template_contents(contents);
        }
        return wrap(r, el.template_contents());
    });
    reflect(I, "s:shadowRootMode:shadowrootmode");
}

void setup_slot(Iface& I) {
    ElementMembers<&is_slot> S(I);
    reflect(I, "s:name");
    S.method("assignedNodes", 0, [](Realm& r, Element& el, Args) {
        std::vector<JsValue> out;
        for (const auto& node : ShadowRoot::assigned_nodes(shared(el))) out.push_back(wrap(r, node));
        return JsValue::make_array(out);
    });
    S.method("assignedElements", 0, [](Realm& r, Element& el, Args) {
        std::vector<JsValue> out;
        for (const auto& node : ShadowRoot::assigned_elements(shared(el))) out.push_back(wrap(r, node));
        return JsValue::make_array(out);
    });
    S.method("assign", 0, [](Realm&, Element&, Args) { return undefined(); });
}

namespace {

/// The dialog focusing steps: a descendant with `autofocus`, else the first
/// focusable descendant in tree order, else the dialog itself, which is given
/// `tabindex="-1"` so that it can hold the focus and Tab can still leave it.
/// A dialog that is not in the document takes nothing (is_focusable says so).
void focus_dialog(Realm& r, Element& dialog) {
    Element* autofocus = nullptr;
    Element* first = nullptr;
    for_each_descendant(dialog, [&](Node& node) {
        if (!node.is_element()) return true;
        auto& element = static_cast<Element&>(node);
        if (!is_focusable(element)) return true;
        if (!first) first = &element;
        if (!element.has_attribute("autofocus")) return true;
        autofocus = &element;
        return false;
    });
    if (autofocus) {
        focus_element(r, autofocus);
        return;
    }
    if (first) {
        focus_element(r, first);
        return;
    }
    if (!dialog.has_attribute("tabindex")) dialog.set_attribute("tabindex", "-1");
    focus_element(r, &dialog);
}

} // namespace

void setup_dialog(Iface& I) {
    ElementMembers<&is_dialog> D(I);
    reflect(I, "b:open");
    D.accessor("returnValue",
        [](Realm& r, Element& el) {
            const JsValue* value = el.script_object() ? slot(wrap(r, el), "returnValue") : nullptr;
            return value ? *value : str("");
        },
        [](Realm& r, Element& el, const JsValue& value) { set_slot(wrap(r, el), "returnValue", str(to_str(value))); });
    D.method("show", 0, [](Realm& r, Element& el, Args) {
        // An ordinary dialog that is already open is an error; a modal one is
        // not, and re-running the focusing steps there would take the focus
        // away from inside the dialog.
        if (el.has_attribute("open")) {
            if (!el.is_modal_dialog()) throw_dom(r, "InvalidStateError", "The dialog is already open.");
            return undefined();
        }
        el.set_attribute("open", "");
        focus_dialog(r, el);
        return undefined();
    });
    D.method("showModal", 0, [](Realm& r, Element& el, Args) {
        if (el.has_attribute("open")) throw_dom(r, "InvalidStateError", "The dialog is already open.");
        if (!el.is_connected()) throw_dom(r, "InvalidStateError", "The dialog is not in a document.");
        // The top layer is not painted; the flag and the document's record of
        // it are what the hit test, the Tab order and close() read back.
        el.set_modal_dialog(true);
        std::shared_ptr<Element> previous;
        auto document = document_of(r, el);
        if (document) {
            previous = document->focused_element();
            document->set_modal_dialog(shared(el));
        }
        if (previous && !previous->is_connected()) previous.reset();
        el.set_attribute("open", "");
        focus_dialog(r, el);
        el.set_dialog_previously_focused(std::move(previous));
        return undefined();
    });
    D.method("close", 0, [](Realm& r, Element& el, Args args) {
        close_dialog(r, el, js_arg(args, 0));
        return undefined();
    });
}

// ---------------------------------------------------------------------------
// The interfaces that are a list of reflected attributes and nothing more
// ---------------------------------------------------------------------------

struct SimpleInterface {
    const char* name;
    const char* reflected;
};

const SimpleInterface kSimple[] = {
    {"HTMLUnknownElement", nullptr},
    {"HTMLHtmlElement", "s:version"},
    {"HTMLHeadElement", nullptr},
    {"HTMLTitleElement", nullptr},
    {"HTMLBaseElement", "r:href s:target"},
    {"HTMLLinkElement", "r:href s:crossOrigin:crossorigin s:rel s:as s:media s:hreflang s:type s:integrity "
                        "s:referrerPolicy:referrerpolicy b:disabled s:charset s:rev s:target"},
    {"HTMLMetaElement", "s:name s:httpEquiv:http-equiv s:content s:scheme s:media"},
    {"HTMLStyleElement", "s:media s:type"},
    {"HTMLBodyElement", "s:text s:link s:vLink:vlink s:aLink:alink s:bgColor:bgcolor s:background"},
    {"HTMLHeadingElement", "s:align"},
    {"HTMLParagraphElement", "s:align"},
    {"HTMLHRElement", "s:align s:color b:noShade:noshade s:size s:width"},
    {"HTMLPreElement", "l:width"},
    {"HTMLQuoteElement", "r:cite"},
    {"HTMLOListElement", "b:reversed l:start=1 s:type b:compact"},
    {"HTMLUListElement", "b:compact s:type"},
    {"HTMLLIElement", "l:value s:type"},
    {"HTMLDListElement", "b:compact"},
    {"HTMLDivElement", "s:align"},
    {"HTMLSpanElement", nullptr},
    {"HTMLBRElement", "s:clear"},
    {"HTMLModElement", "r:cite s:dateTime:datetime"},
    {"HTMLTimeElement", "s:dateTime:datetime"},
    {"HTMLDataElement", "s:value"},
    {"HTMLPictureElement", nullptr},
    {"HTMLSourceElement", "r:src s:type s:srcset s:sizes s:media u:width u:height"},
    {"HTMLIFrameElement", "r:src s:srcdoc s:name s:width s:height s:allow b:allowFullscreen:allowfullscreen "
                          "s:referrerPolicy:referrerpolicy s:loading s:align s:scrolling s:frameBorder:frameborder"},
    {"HTMLEmbedElement", "r:src s:type s:width s:height s:align s:name"},
    {"HTMLObjectElement", "r:data s:type s:name s:width s:height s:useMap:usemap s:align s:border"},
    {"HTMLParamElement", "s:name s:value s:type s:valueType:valuetype"},
    {"HTMLTrackElement", "s:kind r:src s:srclang s:label b:default"},
    {"HTMLMapElement", "s:name"},
    {"HTMLTableCaptionElement", "s:align"},
    {"HTMLTableColElement", "p:span=1 s:align s:ch:char s:chOff:charoff s:vAlign:valign s:width"},
    {"HTMLDetailsElement", "b:open s:name"},
    {"HTMLMenuElement", "b:compact"},
    {"HTMLDirectoryElement", "b:compact"},
    {"HTMLFontElement", "s:color s:face s:size"},
    {"HTMLFrameElement", "s:name s:scrolling r:src s:frameBorder:frameborder b:noResize:noresize"},
    {"HTMLFrameSetElement", "s:cols s:rows"},
    {"HTMLMarqueeElement", "s:behavior s:bgColor:bgcolor s:direction s:height s:width"},
};

void setup_title(Iface& I) {
    Html H(I);
    H.accessor("text",
        [](Realm&, Element& el) {
            std::string text;
            for (const auto& child : el.children()) {
                if (child->is_text()) text += character_data(*child);
            }
            return str(text);
        },
        [](Realm&, Element& el, const JsValue& value) { set_text_content(el, to_str(value)); });
}

void setup_iframe(Iface& I) {
    setup_reflecting(I);
    Html H(I);
    H.token_list("sandbox", "sandbox",
                 {"allow-downloads", "allow-forms", "allow-modals", "allow-orientation-lock",
                  "allow-pointer-lock", "allow-popups", "allow-popups-to-escape-sandbox",
                  "allow-presentation", "allow-same-origin", "allow-scripts", "allow-top-navigation",
                  "allow-top-navigation-by-user-activation", "allow-top-navigation-to-custom-protocols"});
    H.getter("contentWindow", [](Realm& r, Element& el) { return iframe_content_window(r, el); });
    H.getter("contentDocument", [](Realm& r, Element& el) { return iframe_content_document(r, el); });
    H.method("getSVGDocument", 0, [](Realm& r, Element& el, Args) {
        JsValue doc_val = iframe_content_document(r, el);
        Node* n = node_ptr(doc_val);
        if (!n || !n->is_document()) return null();
        auto& d = static_cast<Document&>(*n);
        if (d.content_type() == "image/svg+xml") return doc_val;
        auto root = d.document_element();
        if (root && root->element_namespace() == ElementNamespace::SVG && root->tag_name() == "svg") return doc_val;
        return null();
    });
}

void setup_video(Iface& I) {
    reflect(I, "u:width u:height r:poster b:playsInline:playsinline");
    Html H(I);
    H.getter("videoWidth", [](Realm&, Element&) { return num(0); });
    H.getter("videoHeight", [](Realm&, Element&) { return num(0); });
}

void setup_style_element(Iface& I) {
    setup_reflecting(I);
    Html H(I);
    H.getter("sheet", [](Realm& r, Element& el) { return style_sheet(r, el); });
    // `disabled` is not a content attribute of `<style>` (HTML §4.2.6): the
    // IDL property delegates to the associated sheet's disabled flag, so
    // `styleEl.disabled = true` switches the sheet off without leaving an
    // attribute behind, and `<style disabled>` and `setAttribute("disabled",
    // "")` leave the sheet applied (Chromium 158).
    H.accessor("disabled",
        [](Realm& r, Element& el) { return boolean(style_element_disabled_get(r, el)); },
        [](Realm& r, Element& el, const JsValue& value) {
            style_element_disabled_set(r, el, value.is_truthy());
        });
}

void setup_link_element(Iface& I) {
    setup_reflecting(I);
    Html H(I);
    H.getter("sheet", [](Realm& r, Element& el) { return link_style_sheet(r, el); });
    H.token_list("relList", "rel", {"alternate", "dns-prefetch", "icon", "manifest", "modulepreload", "next",
                                    "pingback", "preconnect", "prefetch", "preload", "search", "stylesheet"});
}

} // namespace

bool set_popover_visibility(Realm& realm, Element& element, bool open) {
    if (element.popover_mode().empty()) {
        throw_dom(realm, "NotSupportedError", "The element has no popover attribute.");
    }
    if (open && !element.is_connected()) {
        throw_dom(realm, "InvalidStateError", "A disconnected popover cannot be shown.");
    }
    const bool old = element.popover_open();
    if (old == open) return true;
    const JsValue target = wrap(realm, element);
    auto event = [&](const char* type, bool cancelable) {
        return make_event(realm, "ToggleEvent", type, false, cancelable,
                          {{"oldState", str(old ? "open" : "closed")},
                           {"newState", str(open ? "open" : "closed")}}, false);
    };
    if (!dispatch(realm, target, event("beforetoggle", open), true)) return false;
    if (element.popover_open() == open) return true;
    if (element.popover_mode().empty()) return false;
    element.set_popover_open(open);
    if (element.queue_popover_toggle(old)) {
        Realm* live = &realm;
        std::weak_ptr<Element> weak = shared(element);
        EventLoop::default_loop().post_task([live, weak]() {
            auto el = weak.lock();
            if (!el || !live->alive) return;
            bool initial = false;
            if (!el->take_popover_toggle(initial) || !el->is_connected()) return;
            const bool current = el->popover_open();
            JsValue toggle = make_event(*live, "ToggleEvent", "toggle", false, false,
                                        {{"oldState", str(initial ? "open" : "closed")},
                                         {"newState", str(current ? "open" : "closed")}}, false);
            dispatch(*live, wrap(*live, *el), toggle, true);
        });
    }
    return true;
}

void activate_popover(Realm& realm, Element& invoker) {
    const std::string* id = invoker.attribute("popovertarget");
    if (!id || id->empty()) return;
    auto root = invoker.shared_from_this();
    for (auto parent = root->parent(); parent; parent = root->parent()) root = std::move(parent);
    auto target = root->descendant_with_id(*id);
    if (!target || !target->is_connected() || target->popover_mode().empty()) return;
    const std::string action = ascii_lower(invoker.get_attribute("popovertargetaction"));
    const bool open = action == "show" ? true : action == "hide" ? false : !target->popover_open();
    set_popover_visibility(realm, *target, open);
}

void close_dialog(Realm& r, Element& el, const JsValue& return_value) {
    if (!el.has_attribute("open")) return;
    JsValue self = wrap(r, el);
    if (!return_value.is_undefined()) set_slot(self, "returnValue", str(to_str(return_value)));
    const bool was_modal = el.is_modal_dialog();
    auto previous = el.dialog_previously_focused();
    el.set_modal_dialog(false);
    el.set_dialog_previously_focused(nullptr);
    auto document = document_of(r, el);
    if (document && document->modal_dialog().get() == &el) document->set_modal_dialog(nullptr);
    el.remove_attribute("open");
    // A modal dialog gives the focus back to the element that had it when it
    // opened. Anything else unfocuses: the dialog's own control is hidden now,
    // so keeping the focus on it would be a focus on nothing.
    if (was_modal && previous && previous->is_connected() && is_focusable(*previous)) {
        focus_element(r, previous.get());
    } else {
        focus_element(r, nullptr, document);
    }
    // The close event comes as a task, after the caller has finished.
    Realm* realm = &r;
    EventLoop::default_loop().post_task([realm, self]() {
        if (realm->alive) fire(*realm, self, "close");
    });
}

void note_svg_view_box_changed(Element& element, const AttributeChange& change) {
    if (element.element_namespace() != ElementNamespace::SVG || element.tag_name() != "svg" ||
        change.namespace_uri || !change.local_name || *change.local_name != "viewBox") return;
    auto* wrapper = static_cast<JsObject*>(element.script_object());
    if (!wrapper) return;
    auto* found = wrapper->find_slot("svgViewBox");
    if (!found) return;
    auto* state = state_of<SvgAnimatedRectState>(*found);
    if (state) state->box->loaded = false;
}

void reflect_attributes(Iface& I, const char* description) {
    reflect(I, description);
}

void register_html_interfaces() {
    const auto element_ctor = &construct_custom_element;
    register_interface({"HTMLElement", "Element", setup_html_element, element_ctor, 0, nullptr});
    register_interface({"SVGAnimatedString", nullptr, setup_svg_animated_string, nullptr, 0, nullptr});
    register_interface({"SVGAnimatedRect", nullptr, setup_svg_animated_rect, nullptr, 0, nullptr});
    register_interface({"SVGRect", nullptr, setup_svg_rect, nullptr, 0, nullptr});
    register_interface({"SVGMatrix", nullptr, setup_svg_matrix, nullptr, 0, nullptr});
    register_interface({"SVGPoint", nullptr, setup_svg_point, nullptr, 0, nullptr});
    register_interface({"DOMMatrix", nullptr, setup_dom_matrix, construct_dom_matrix, 0, nullptr});
    register_interface({"SVGLength", nullptr, setup_svg_length, nullptr, 0, nullptr});
    register_interface({"SVGAnimatedLength", nullptr, setup_svg_animated_length, nullptr, 0, nullptr});
    register_interface({"SVGLengthList", nullptr, setup_svg_length_list, nullptr, 0, nullptr});
    register_interface({"SVGAnimatedLengthList", nullptr, setup_svg_animated_length_list, nullptr, 0, nullptr});
    register_interface({"SVGPreserveAspectRatio", nullptr, setup_svg_preserve_aspect_ratio, nullptr, 0, nullptr});
    register_interface({"SVGAnimatedPreserveAspectRatio", nullptr, setup_svg_animated_preserve_aspect_ratio, nullptr, 0, nullptr});
    register_interface({"SVGElement", "Element", setup_svg_element, nullptr, 0, nullptr});
    register_interface({"SVGGraphicsElement", "SVGElement", setup_svg_graphics_element, nullptr, 0, nullptr});
    register_interface({"SVGSVGElement", "SVGGraphicsElement", setup_svg_svg_element, nullptr, 0, nullptr});
    register_interface({"SVGSymbolElement", "SVGGraphicsElement", setup_svg_fit_to_view_box, nullptr, 0, nullptr});
    register_interface({"SVGMarkerElement", "SVGElement", setup_svg_marker_element, nullptr, 0, nullptr});
    register_interface({"SVGPatternElement", "SVGElement", setup_svg_fit_to_view_box, nullptr, 0, nullptr});
    register_interface({"SVGViewElement", "SVGElement", setup_svg_fit_to_view_box, nullptr, 0, nullptr});
    // The graphics elements: place in the chain is all that is set here, because
    // `getBBox` is SVGGraphicsElement's and is reached through the parent.
    for (const char* name : {"SVGGElement", "SVGRectElement", "SVGCircleElement", "SVGEllipseElement",
                             "SVGLineElement", "SVGPathElement", "SVGPolygonElement", "SVGPolylineElement",
                             "SVGImageElement", "SVGForeignObjectElement", "SVGUseElement", "SVGAElement",
                             "SVGSwitchElement"}) {
        register_interface({name, "SVGGraphicsElement", setup_svg_length_attributes, nullptr, 0, nullptr});
    }
    // The text family is a chain of its own: `text` and `tspan` are
    // SVGTextPositioningElements (the four length *lists*), `textPath` is only
    // an SVGTextContentElement, and all three are graphics elements.
    register_interface(InterfaceDef{"SVGTextContentElement", "SVGGraphicsElement", setup_svg_length_attributes, nullptr, 0, nullptr});
    register_interface(InterfaceDef{"SVGTextPositioningElement", "SVGTextContentElement", setup_svg_text_positioning_element, nullptr, 0, nullptr});
    register_interface(InterfaceDef{"SVGTextElement", "SVGTextPositioningElement", setup_svg_text_element, nullptr, 0, nullptr});
    register_interface(InterfaceDef{"SVGTSpanElement", "SVGTextPositioningElement", setup_svg_tspan_element, nullptr, 0, nullptr});
    register_interface(InterfaceDef{"SVGTextPathElement", "SVGTextContentElement", setup_svg_text_path_element, nullptr, 0, nullptr});
    // `defs` is a graphics element after all: Chromium 158 answers its
    // `getBBox()` with the content inside (`0 0 3 4` for a `3x4` rect),
    // and its `getCTM()`.
    register_interface({"SVGDefsElement", "SVGGraphicsElement", nullptr, nullptr, 0, nullptr});
    // Interfaces of their own, but not graphics elements: they inherit
    // SVGElement, so none of them has `getBBox()` -- measured on the
    // landing session's trial page, where `clipPath`, `mask`, `pattern`,
    // `marker`, `title`, `desc` and the gradients all throw.
    for (const char* name : {"SVGDescElement", "SVGMetadataElement", "SVGStyleElement",
                             "SVGScriptElement", "SVGStopElement", "SVGLinearGradientElement",
                             "SVGRadialGradientElement", "SVGClipPathElement", "SVGMaskElement",
                             "SVGFilterElement", "SVGFEGaussianBlurElement", "SVGFEOffsetElement",
                             "SVGFEBlendElement", "SVGFEColorMatrixElement", "SVGFEFloodElement",
                             "SVGFECompositeElement", "SVGFEMergeElement", "SVGFEImageElement",
                             "SVGFETileElement", "SVGFETurbulenceElement", "SVGFEDropShadowElement",
                             "SVGAnimateElement", "SVGSetElement", "SVGAnimateTransformElement"}) {
        register_interface({name, "SVGElement", nullptr, nullptr, 0, nullptr});
    }
    register_interface({"SVGTitleElement", "SVGElement", nullptr, nullptr, 0, nullptr});

    for (const auto& simple : kSimple) {
        InterfaceDef def{simple.name, "HTMLElement", setup_reflecting, element_ctor, 0, nullptr, simple.reflected};
        const std::string name = simple.name;
        if (name == "HTMLTitleElement") def.setup = setup_title;
        else if (name == "HTMLIFrameElement") def.setup = setup_iframe;
        else if (name == "HTMLStyleElement") def.setup = setup_style_element;
        else if (name == "HTMLLinkElement") def.setup = setup_link_element;
        register_interface(def);
    }
    register_interface({"HTMLAnchorElement", "HTMLElement", setup_hyperlink, element_ctor, 0, nullptr});
    register_interface({"HTMLAreaElement", "HTMLElement", setup_hyperlink, element_ctor, 0, nullptr});
    register_interface({"HTMLImageElement", "HTMLElement", setup_image, element_ctor, 0, nullptr});
    register_interface({"HTMLScriptElement", "HTMLElement", setup_script, element_ctor, 0, nullptr});
    register_interface({"CanvasGradient", nullptr, setup_canvas_gradient, nullptr, 0, nullptr});
    register_interface({"CanvasPattern", nullptr, setup_canvas_pattern, nullptr, 0, nullptr});
    register_interface({"TextMetrics", nullptr, setup_text_metrics, nullptr, 0, nullptr});
    register_interface({"CanvasRenderingContext2D", nullptr, setup_canvas_2d_context, nullptr, 0, nullptr});
    register_interface({"OffscreenCanvasRenderingContext2D", nullptr, setup_canvas_2d_context, nullptr, 0, nullptr});
    register_interface({"HTMLCanvasElement", "HTMLElement", setup_canvas, element_ctor, 0, nullptr});
    register_interface({"OffscreenCanvas", nullptr, setup_offscreen_canvas, construct_offscreen_canvas, 2, nullptr});
    register_interface({"Path2D", nullptr, setup_path2d, construct_path2d, 0, nullptr});
    register_interface({"ImageData", nullptr, setup_image_data, construct_image_data, 2, nullptr});
    register_interface({"WebGLRenderingContext", nullptr, setup_webgl_rendering_context, nullptr, 0, nullptr});
    register_interface({"WebGL2RenderingContext", nullptr, setup_webgl2_rendering_context, nullptr, 0, nullptr});
    register_interface({"WebGLShader", nullptr, nullptr, nullptr, 0, nullptr});
    register_interface({"WebGLProgram", nullptr, nullptr, nullptr, 0, nullptr});
    register_interface({"WebGLBuffer", nullptr, nullptr, nullptr, 0, nullptr});
    register_interface({"WebGLTexture", nullptr, nullptr, nullptr, 0, nullptr});
    register_interface({"WebGLFramebuffer", nullptr, nullptr, nullptr, 0, nullptr});
    register_interface({"WebGLRenderbuffer", nullptr, nullptr, nullptr, 0, nullptr});
    register_interface({"WebGLUniformLocation", nullptr, nullptr, nullptr, 0, nullptr});
    register_interface({"WebGLActiveInfo", nullptr, setup_webgl_active_info, nullptr, 0, nullptr});
    register_interface({"WebGLShaderPrecisionFormat", nullptr, setup_webgl_precision_format, nullptr, 0, nullptr});
    register_interface({"WebGLVertexArrayObject", nullptr, nullptr, nullptr, 0, nullptr});
    register_interface({"HTMLMediaElement", "HTMLElement", setup_media, element_ctor, 0, nullptr});
    register_interface({"HTMLAudioElement", "HTMLMediaElement", nullptr, element_ctor, 0, nullptr});
    register_interface({"HTMLVideoElement", "HTMLMediaElement", setup_video, element_ctor, 0, nullptr});
    // HTML §4.8.11.3 and §"TimeRanges": constructible by name from a script,
    // not constructible by `new` (Chrome and Firefox agree).
    register_interface({"TimeRanges", nullptr, setup_time_ranges, nullptr, 0, nullptr});
    register_interface({"MediaError", nullptr, setup_media_error, nullptr, 0, nullptr});
    register_interface({"HTMLTableElement", "HTMLElement", setup_table, element_ctor, 0, nullptr});
    register_interface({"HTMLTableSectionElement", "HTMLElement", setup_table_section, element_ctor, 0, nullptr});
    register_interface({"HTMLTableRowElement", "HTMLElement", setup_table_row, element_ctor, 0, nullptr});
    register_interface({"HTMLTableCellElement", "HTMLElement", setup_table_cell, element_ctor, 0, nullptr});
    register_interface({"HTMLTemplateElement", "HTMLElement", setup_template, element_ctor, 0, nullptr});
    register_interface({"HTMLSlotElement", "HTMLElement", setup_slot, element_ctor, 0, nullptr});
    register_interface({"HTMLDialogElement", "HTMLElement", setup_dialog, element_ctor, 0, nullptr});
    register_media_interfaces();
}

JsValue make_time_ranges_with(Realm& realm, std::vector<std::pair<double, double>> ranges) {
    return make_time_ranges(realm, std::move(ranges));
}

void note_canvas_attribute_changed(Realm& realm, Element& canvas) {
    reset_canvas_for_attribute_change(realm, canvas);
}

void discard_canvas_document(const Document& document) {
    std::erase_if(canvas_coordinate_lifetimes, [&](const auto& entry) {
        auto state = entry.lock();
        if (!state) return true;
        if (auto canvas = state->canvas.lock(); canvas && canvas->owner_document().get() == &document && !state->lost) {
            state->lost = true;
            // Chromium resets a retained HTML context's smoothing fields
            // when its document goes away, and its shadow fields too
            // (Phase 1665), but later setters still work (and an authored
            // conversion that discards it may write the new value). Only
            // these fields are touched; offscreen and other members are
            // independent of this bounded change. The current path is also
            // discarded, so a retained context cannot close or query a path
            // that belonged to the ended document (Phase 1724).
            if (auto context = canvas->canvas_context()) {
                context->discard_html_document();
                context->begin_path();
                context->image_smoothing_enabled = true;
                context->image_smoothing_quality = "low";
                context->shadow_blur = 0.0;
                context->shadow_color = Color(0, 0, 0, 0);
                context->shadow_offset_x = 0.0f;
                context->shadow_offset_y = 0.0f;
            }
        }
        return false;
    });
}

} // namespace dom
} // namespace litebird
