#include "litebird/render/MediaAudioCodecs.hpp"

#include "litebird/net/DataUrl.hpp"
#include "litebird/render/RasterBudget.hpp"
#include "litebird/render/Mp3Container.hpp"
#include "litebird/render/Vp8Decoder.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>

namespace litebird {

namespace {

constexpr uint16_t kMaxWavChannels = 32;
constexpr std::size_t kMaxWavTotalSamples = 64u * 1024u * 1024u;
constexpr double kTwoPi = 6.28318530717958647692;

uint16_t read_u16_le(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t read_u32_le(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

std::string ascii_lower_str(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

std::string trim_ws(std::string_view s) {
    std::size_t b = 0;
    while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    std::size_t e = s.size();
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    return std::string(s.substr(b, e - b));
}

bool starts_with(std::string_view s, std::string_view prefix) {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}

bool is_hex_str(std::string_view s) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (!std::isxdigit(c)) return false;
    }
    return true;
}

} // namespace

// --- PCM WAV decoder --------------------------------------------------------

bool decode_wav(const uint8_t* data, std::size_t size, WavAudio& out, std::string& error) {
    out = WavAudio{};
    if (!data || size < 12) {
        error = "WAV buffer too small for RIFF header";
        return false;
    }
    if (std::memcmp(data, "RIFF", 4) != 0 || std::memcmp(data + 8, "WAVE", 4) != 0) {
        error = "Not a RIFF/WAVE container";
        return false;
    }

    bool have_fmt = false;
    bool have_data = false;
    uint16_t audio_format = 0;
    uint16_t num_channels = 0;
    uint32_t sample_rate = 0;
    uint16_t bits_per_sample = 0;
    uint16_t block_align = 0;
    const uint8_t* pcm_ptr = nullptr;
    std::size_t pcm_bytes = 0;

    std::size_t pos = 12;
    while (pos + 8 <= size) {
        const char* cid = reinterpret_cast<const char*>(data + pos);
        const uint32_t chunk_size = read_u32_le(data + pos + 4);
        pos += 8;
        const std::size_t avail = size - pos;
        const std::size_t clamped = std::min<std::size_t>(chunk_size, avail);

        if (std::memcmp(cid, "fmt ", 4) == 0) {
            if (clamped < 16) {
                error = "WAV fmt chunk truncated";
                return false;
            }
            audio_format = read_u16_le(data + pos);
            num_channels = read_u16_le(data + pos + 2);
            sample_rate = read_u32_le(data + pos + 4);
            block_align = read_u16_le(data + pos + 12);
            bits_per_sample = read_u16_le(data + pos + 14);
            // WAVE_FORMAT_EXTENSIBLE (0xFFFE): read SubFormat GUID's first 2 bytes.
            if (audio_format == 0xFFFE && clamped >= 40) {
                audio_format = read_u16_le(data + pos + 24);
            }
            have_fmt = true;
        } else if (std::memcmp(cid, "data", 4) == 0) {
            pcm_ptr = data + pos;
            pcm_bytes = clamped;
            have_data = true;
            if (have_fmt) break;
        }

        const std::size_t step = static_cast<std::size_t>(chunk_size) + (chunk_size & 1u);
        if (step > size - pos) break;
        pos += step;
    }

    if (!have_fmt || !have_data) {
        error = "WAV missing fmt or data chunk";
        return false;
    }
    if (audio_format != 1 && audio_format != 3) {
        error = "Unsupported WAV audio format (only PCM and IEEE float are supported)";
        return false;
    }
    if (num_channels == 0 || num_channels > kMaxWavChannels) {
        error = "Invalid WAV channel count";
        return false;
    }
    if (sample_rate == 0 || sample_rate > 768000u) {
        error = "Invalid WAV sample rate";
        return false;
    }
    const bool valid_pcm_bps = (audio_format == 1) &&
        (bits_per_sample == 8 || bits_per_sample == 16 || bits_per_sample == 24 || bits_per_sample == 32);
    const bool valid_flt_bps = (audio_format == 3) && (bits_per_sample == 32);
    if (!valid_pcm_bps && !valid_flt_bps) {
        error = "Unsupported WAV bits per sample";
        return false;
    }

    const std::size_t bytes_per_sample = bits_per_sample / 8u;
    const std::size_t computed_align = static_cast<std::size_t>(num_channels) * bytes_per_sample;
    const std::size_t frame_bytes = (block_align >= computed_align) ? block_align : computed_align;
    if (frame_bytes == 0) {
        error = "Zero WAV frame size";
        return false;
    }

    const std::size_t num_frames = pcm_bytes / frame_bytes;
    if (num_frames > kMaxWavTotalSamples / num_channels) {
        error = "WAV audio exceeds sample budget";
        return false;
    }

    out.sample_rate = sample_rate;
    out.num_channels = num_channels;
    out.bits_per_sample = bits_per_sample;
    out.audio_format = audio_format;
    out.num_frames = num_frames;
    out.duration_seconds = static_cast<double>(num_frames) / static_cast<double>(sample_rate);
    out.channels.assign(num_channels, std::vector<float>(num_frames, 0.0f));

    for (std::size_t f = 0; f < num_frames; ++f) {
        const uint8_t* fp = pcm_ptr + f * frame_bytes;
        for (uint16_t ch = 0; ch < num_channels; ++ch) {
            const uint8_t* sp = fp + static_cast<std::size_t>(ch) * bytes_per_sample;
            float sample = 0.0f;
            if (audio_format == 1) {
                if (bits_per_sample == 8) {
                    sample = (static_cast<float>(sp[0]) - 128.0f) / 128.0f;
                } else if (bits_per_sample == 16) {
                    const int16_t v = static_cast<int16_t>(read_u16_le(sp));
                    sample = static_cast<float>(v) / 32768.0f;
                } else if (bits_per_sample == 24) {
                    int32_t v = static_cast<int32_t>(sp[0]) |
                                (static_cast<int32_t>(sp[1]) << 8) |
                                (static_cast<int32_t>(sp[2]) << 16);
                    if (v & 0x800000) v |= ~0xFFFFFF;
                    sample = static_cast<float>(v) / 8388608.0f;
                } else if (bits_per_sample == 32) {
                    const int32_t v = static_cast<int32_t>(read_u32_le(sp));
                    sample = static_cast<float>(static_cast<double>(v) / 2147483648.0);
                }
            } else {
                const uint32_t bits = read_u32_le(sp);
                float v = 0.0f;
                std::memcpy(&v, &bits, sizeof(float));
                sample = std::isfinite(v) ? std::clamp(v, -1.0f, 1.0f) : 0.0f;
            }
            out.channels[ch][f] = sample;
        }
    }
    return true;
}

bool decode_wav_data_uri(std::string_view url, WavAudio& out, std::string& error) {
    // Strip fragment per Fetch data: URL processor contract.
    if (const std::size_t hash = url.find('#'); hash != std::string_view::npos) {
        url = url.substr(0, hash);
    }
    MimeType mime;
    std::string body;
    if (!process_data_url(url, mime, body)) {
        error = "Malformed data: URL";
        return false;
    }
    return decode_wav(reinterpret_cast<const uint8_t*>(body.data()), body.size(), out, error);
}

// --- MIME / Codec registries ------------------------------------------------

bool media_source_is_type_supported(std::string_view mime_type) {
    if (mime_type.empty()) return false;
    MimeType parsed;
    if (!MimeType::parse(mime_type, parsed)) return false;
    const std::string essence = parsed.essence();

    const bool is_mp4 = (essence == "video/mp4" || essence == "audio/mp4");
    const bool is_webm = (essence == "video/webm" || essence == "audio/webm");
    const bool is_mpeg = (essence == "audio/mpeg");
    const bool is_wav = (essence == "audio/wav" || essence == "audio/wave" || essence == "audio/x-wav");
    if (!is_mp4 && !is_webm && !is_mpeg && !is_wav) return false;

    const std::string* codecs_param = parsed.parameter("codecs");
    if (!codecs_param) {
        // Bare container without codecs: audio/mpeg and audio/wav are unambiguous;
        // video/mp4 and video/webm also commonly queried without codecs in feature checks.
        return true;
    }

    std::string_view rest = *codecs_param;
    bool any = false;
    while (!rest.empty()) {
        const std::size_t comma = rest.find(',');
        std::string token = ascii_lower_str(trim_ws(comma == std::string_view::npos ? rest : rest.substr(0, comma)));
        rest = (comma == std::string_view::npos) ? std::string_view{} : rest.substr(comma + 1);
        if (token.empty()) return false;
        any = true;

        bool ok = false;
        if (is_mp4) {
            if (essence == "video/mp4") {
                ok = starts_with(token, "avc1.") || starts_with(token, "avc3.") ||
                     starts_with(token, "av01.") || starts_with(token, "vp09.") ||
                     token == "vp9" || starts_with(token, "mp4a.") || token == "opus" || token == "flac";
            } else {
                ok = starts_with(token, "mp4a.") || token == "opus" || token == "flac" || token == "mp3";
            }
        } else if (is_webm) {
            if (essence == "video/webm") {
                ok = token == "vp8" || token == "vp9" || starts_with(token, "vp09.") ||
                     starts_with(token, "av01.") || token == "vorbis" || token == "opus";
            } else {
                ok = token == "vorbis" || token == "opus";
            }
        } else if (is_mpeg) {
            ok = token == "mp3" || token == "mp4a.40.34";
        } else if (is_wav) {
            ok = token == "1" || token == "3" || token == "pcm";
        }
        if (!ok) return false;
    }
    return any;
}

bool webcodecs_video_codec_supported(std::string_view codec_in) {
    const std::string c = ascii_lower_str(trim_ws(codec_in));
    if (c.empty()) return false;
    if (c == "vp8") return true;
    if (starts_with(c, "vp09.")) return c.size() >= 10;
    if (starts_with(c, "avc1.") || starts_with(c, "avc3.")) {
        return c.size() == 11 && is_hex_str(std::string_view(c).substr(5));
    }
    if (starts_with(c, "av01.")) return c.size() >= 10;
    return false;
}

bool webcodecs_audio_codec_supported(std::string_view codec_in) {
    const std::string c = ascii_lower_str(trim_ws(codec_in));
    if (c.empty()) return false;
    if (c == "opus" || c == "flac" || c == "mp3" || c == "vorbis" ||
        c == "ulaw" || c == "alaw" ||
        c == "pcm-u8" || c == "pcm-s16" || c == "pcm-s24" || c == "pcm-s32" || c == "pcm-f32") {
        return true;
    }
    if (starts_with(c, "mp4a.")) return c.size() >= 7;
    return false;
}

// --- WebCodecs pixel & audio layouts + VP8 bridge ---------------------------

bool video_pixel_format_layout(std::string_view format, int width, int height,
                               std::vector<VideoPlaneLayout>& planes,
                               std::size_t& total_bytes) {
    planes.clear();
    total_bytes = 0;
    if (width <= 0 || height <= 0 || !RasterBudget::allows(width, height)) return false;

    const std::size_t w = static_cast<std::size_t>(width);
    const std::size_t h = static_cast<std::size_t>(height);

    if (format == "RGBA" || format == "RGBX" || format == "BGRA" || format == "BGRX") {
        const std::size_t stride = w * 4u;
        planes.push_back({0, stride, h});
        total_bytes = stride * h;
        return true;
    }
    if (format == "I420" || format == "I420A") {
        const std::size_t cw = (w + 1u) / 2u;
        const std::size_t ch = (h + 1u) / 2u;
        const std::size_t y_size = w * h;
        const std::size_t c_size = cw * ch;
        planes.push_back({0, w, h});
        planes.push_back({y_size, cw, ch});
        planes.push_back({y_size + c_size, cw, ch});
        total_bytes = y_size + 2u * c_size;
        if (format == "I420A") {
            planes.push_back({total_bytes, w, h});
            total_bytes += y_size;
        }
        return true;
    }
    if (format == "NV12") {
        const std::size_t cw = ((w + 1u) / 2u) * 2u;
        const std::size_t ch = (h + 1u) / 2u;
        const std::size_t y_size = w * h;
        planes.push_back({0, w, h});
        planes.push_back({y_size, cw, ch});
        total_bytes = y_size + cw * ch;
        return true;
    }
    if (format == "I422") {
        const std::size_t cw = (w + 1u) / 2u;
        const std::size_t y_size = w * h;
        const std::size_t c_size = cw * h;
        planes.push_back({0, w, h});
        planes.push_back({y_size, cw, h});
        planes.push_back({y_size + c_size, cw, h});
        total_bytes = y_size + 2u * c_size;
        return true;
    }
    if (format == "I444") {
        const std::size_t p_size = w * h;
        planes.push_back({0, w, h});
        planes.push_back({p_size, w, h});
        planes.push_back({2u * p_size, w, h});
        total_bytes = 3u * p_size;
        return true;
    }
    return false;
}

bool audio_sample_format_info(std::string_view format, std::size_t& bytes_per_sample, bool& is_planar) {
    if (format == "u8") { bytes_per_sample = 1; is_planar = false; return true; }
    if (format == "s16") { bytes_per_sample = 2; is_planar = false; return true; }
    if (format == "s32") { bytes_per_sample = 4; is_planar = false; return true; }
    if (format == "f32") { bytes_per_sample = 4; is_planar = false; return true; }
    if (format == "u8-planar") { bytes_per_sample = 1; is_planar = true; return true; }
    if (format == "s16-planar") { bytes_per_sample = 2; is_planar = true; return true; }
    if (format == "s32-planar") { bytes_per_sample = 4; is_planar = true; return true; }
    if (format == "f32-planar") { bytes_per_sample = 4; is_planar = true; return true; }
    return false;
}

bool decode_vp8_to_rgba(const uint8_t* data, std::size_t size,
                        int& out_width, int& out_height,
                        std::vector<uint8_t>& out_rgba,
                        std::string& error) {
    Vp8Decoder::Frame frame;
    const auto status = Vp8Decoder::decode(data, size, frame, error);
    if (status != Vp8Decoder::Status::Ok) return false;
    std::vector<uint32_t> argb;
    Vp8Decoder::to_argb(frame, nullptr, 0, argb);
    out_width = frame.width;
    out_height = frame.height;
    out_rgba.resize(static_cast<std::size_t>(out_width) * out_height * 4u);
    for (std::size_t i = 0; i < argb.size(); ++i) {
        const uint32_t p = argb[i];
        out_rgba[i * 4u] = static_cast<uint8_t>((p >> 16) & 0xFF);
        out_rgba[i * 4u + 1u] = static_cast<uint8_t>((p >> 8) & 0xFF);
        out_rgba[i * 4u + 2u] = static_cast<uint8_t>(p & 0xFF);
        out_rgba[i * 4u + 3u] = static_cast<uint8_t>((p >> 24) & 0xFF);
    }
    return true;
}

// --- Web Audio offline DSP renderer -----------------------------------------

void render_offline_audio_graph(OfflineAudioBufferData& output,
                                const std::vector<OfflineOscillatorSpec>& oscillators,
                                const std::vector<OfflineBufferSourceSpec>& buffer_sources) {
    if (output.number_of_channels <= 0 || output.length == 0 || output.sample_rate <= 0.0) return;
    output.channels.assign(static_cast<std::size_t>(output.number_of_channels),
                           std::vector<float>(output.length, 0.0f));

    for (const auto& osc : oscillators) {
        const double freq = osc.frequency * std::pow(2.0, osc.detune / 1200.0);
        if (!std::isfinite(freq) || freq <= 0.0 || !std::isfinite(osc.gain) || osc.gain == 0.0) continue;
        const std::size_t start_f = osc.start_time > 0.0
            ? static_cast<std::size_t>(std::min<double>(osc.start_time * output.sample_rate, static_cast<double>(output.length)))
            : 0u;
        const std::size_t end_f = (osc.stop_time >= 0.0)
            ? static_cast<std::size_t>(std::min<double>(osc.stop_time * output.sample_rate, static_cast<double>(output.length)))
            : output.length;
        if (end_f <= start_f) continue;

        double phase = 0.0;
        const double phase_inc = freq / output.sample_rate;
        for (std::size_t f = start_f; f < end_f; ++f) {
            double s = 0.0;
            switch (osc.type) {
                case AudioOscillatorType::Sine:
                    s = std::sin(phase * kTwoPi);
                    break;
                case AudioOscillatorType::Square:
                    s = (phase < 0.5) ? 1.0 : -1.0;
                    break;
                case AudioOscillatorType::Sawtooth:
                    s = 2.0 * phase - 1.0;
                    break;
                case AudioOscillatorType::Triangle:
                    s = (phase < 0.25) ? (4.0 * phase)
                        : (phase < 0.75) ? (2.0 - 4.0 * phase)
                        : (4.0 * phase - 4.0);
                    break;
            }
            const float val = static_cast<float>(s * osc.gain);
            for (int ch = 0; ch < output.number_of_channels; ++ch) {
                output.channels[static_cast<std::size_t>(ch)][f] += val;
            }
            phase += phase_inc;
            phase -= std::floor(phase);
        }
    }

    for (const auto& src : buffer_sources) {
        if (!src.buffer || src.buffer->length == 0 || src.buffer->channels.empty()) continue;
        if (!std::isfinite(src.playback_rate) || src.playback_rate <= 0.0 || src.gain == 0.0) continue;
        const std::size_t start_f = src.start_time > 0.0
            ? static_cast<std::size_t>(std::min<double>(src.start_time * output.sample_rate, static_cast<double>(output.length)))
            : 0u;
        const std::size_t end_f = (src.stop_time >= 0.0)
            ? static_cast<std::size_t>(std::min<double>(src.stop_time * output.sample_rate, static_cast<double>(output.length)))
            : output.length;
        if (end_f <= start_f) continue;

        const double rate = src.playback_rate * (src.buffer->sample_rate / output.sample_rate);
        const std::size_t src_chs = src.buffer->channels.size();
        for (std::size_t f = start_f; f < end_f; ++f) {
            double pos = static_cast<double>(f - start_f) * rate;
            if (src.loop) {
                pos = std::fmod(pos, static_cast<double>(src.buffer->length));
            } else if (pos >= static_cast<double>(src.buffer->length)) {
                break;
            }
            const std::size_t i0 = static_cast<std::size_t>(pos);
            const std::size_t i1 = std::min(i0 + 1u, src.buffer->length - 1u);
            const double frac = pos - static_cast<double>(i0);
            for (int ch = 0; ch < output.number_of_channels; ++ch) {
                const std::size_t sch = (static_cast<std::size_t>(ch) < src_chs) ? static_cast<std::size_t>(ch) : 0u;
                const auto& ch_data = src.buffer->channels[sch];
                const double v = ch_data[i0] * (1.0 - frac) + ch_data[i1] * frac;
                output.channels[static_cast<std::size_t>(ch)][f] += static_cast<float>(v * src.gain);
            }
        }
    }
}

namespace {

/// The Layer II allocation tables' per-band row entry: the quantizer class
/// an allocation value names.
struct MpegLayer2Alloc {
    uint16_t steps;    ///< quantization levels
    uint16_t bits;     ///< the code's bits (the linear classes' sample bits)
    uint16_t group;    ///< 3 = linear samples, else the grouped class's levels
    uint16_t quant;    ///< the requantization constants' index
};

// The synthesis window, ISO/IEC 11172-3 Table B.3 (D), 512 coefficients
// as the ISO reference source (dist10) publishes them.
static const double kSynthesisWindow[512] = {
    0.000000000, -0.000015259, -0.000015259, -0.000015259,
    -0.000015259, -0.000015259, -0.000015259, -0.000030518,
    -0.000030518, -0.000030518, -0.000030518, -0.000045776,
    -0.000045776, -0.000061035, -0.000061035, -0.000076294,
    -0.000076294, -0.000091553, -0.000106812, -0.000106812,
    -0.000122070, -0.000137329, -0.000152588, -0.000167847,
    -0.000198364, -0.000213623, -0.000244141, -0.000259399,
    -0.000289917, -0.000320435, -0.000366211, -0.000396729,
    -0.000442505, -0.000473022, -0.000534058, -0.000579834,
    -0.000625610, -0.000686646, -0.000747681, -0.000808716,
    -0.000885010, -0.000961304, -0.001037598, -0.001113892,
    -0.001205444, -0.001296997, -0.001388550, -0.001480103,
    -0.001586914, -0.001693726, -0.001785278, -0.001907349,
    -0.002014160, -0.002120972, -0.002243042, -0.002349854,
    -0.002456665, -0.002578735, -0.002685547, -0.002792358,
    -0.002899170, -0.002990723, -0.003082275, -0.003173828,
    0.003250122, 0.003326416, 0.003387451, 0.003433228,
    0.003463745, 0.003479004, 0.003479004, 0.003463745,
    0.003417969, 0.003372192, 0.003280640, 0.003173828,
    0.003051758, 0.002883911, 0.002700806, 0.002487183,
    0.002227783, 0.001937866, 0.001617432, 0.001266479,
    0.000869751, 0.000442505, -0.000030518, -0.000549316,
    -0.001098633, -0.001693726, -0.002334595, -0.003005981,
    -0.003723145, -0.004486084, -0.005294800, -0.006118774,
    -0.007003784, -0.007919312, -0.008865356, -0.009841919,
    -0.010848999, -0.011886597, -0.012939453, -0.014022827,
    -0.015121460, -0.016235352, -0.017349243, -0.018463135,
    -0.019577026, -0.020690918, -0.021789551, -0.022857666,
    -0.023910522, -0.024932861, -0.025909424, -0.026840210,
    -0.027725220, -0.028533936, -0.029281616, -0.029937744,
    -0.030532837, -0.031005859, -0.031387329, -0.031661987,
    -0.031814575, -0.031845093, -0.031738281, -0.031478882,
    0.031082153, 0.030517578, 0.029785156, 0.028884888,
    0.027801514, 0.026535034, 0.025085449, 0.023422241,
    0.021575928, 0.019531250, 0.017257690, 0.014801025,
    0.012115479, 0.009231567, 0.006134033, 0.002822876,
    -0.000686646, -0.004394531, -0.008316040, -0.012420654,
    -0.016708374, -0.021179199, -0.025817871, -0.030609131,
    -0.035552979, -0.040634155, -0.045837402, -0.051132202,
    -0.056533813, -0.061996460, -0.067520142, -0.073059082,
    -0.078628540, -0.084182739, -0.089706421, -0.095169067,
    -0.100540161, -0.105819702, -0.110946655, -0.115921021,
    -0.120697021, -0.125259399, -0.129562378, -0.133590698,
    -0.137298584, -0.140670776, -0.143676758, -0.146255493,
    -0.148422241, -0.150115967, -0.151306152, -0.151962280,
    -0.152069092, -0.151596069, -0.150497437, -0.148773193,
    -0.146362305, -0.143264771, -0.139450073, -0.134887695,
    -0.129577637, -0.123474121, -0.116577148, -0.108856201,
    0.100311279, 0.090927124, 0.080688477, 0.069595337,
    0.057617187, 0.044784546, 0.031082153, 0.016510010,
    0.001068115, -0.015228271, -0.032379150, -0.050354004,
    -0.069168091, -0.088775635, -0.109161377, -0.130310059,
    -0.152206421, -0.174789429, -0.198059082, -0.221984863,
    -0.246505737, -0.271591187, -0.297210693, -0.323318481,
    -0.349868774, -0.376800537, -0.404083252, -0.431655884,
    -0.459472656, -0.487472534, -0.515609741, -0.543823242,
    -0.572036743, -0.600219727, -0.628295898, -0.656219482,
    -0.683914185, -0.711318970, -0.738372803, -0.765029907,
    -0.791213989, -0.816864014, -0.841949463, -0.866363525,
    -0.890090942, -0.913055420, -0.935195923, -0.956481934,
    -0.976852417, -0.996246338, -1.014617920, -1.031936646,
    -1.048156738, -1.063217163, -1.077117920, -1.089782715,
    -1.101211548, -1.111373901, -1.120223999, -1.127746582,
    -1.133926392, -1.138763428, -1.142211914, -1.144287109,
    1.144989014, 1.144287109, 1.142211914, 1.138763428,
    1.133926392, 1.127746582, 1.120223999, 1.111373901,
    1.101211548, 1.089782715, 1.077117920, 1.063217163,
    1.048156738, 1.031936646, 1.014617920, 0.996246338,
    0.976852417, 0.956481934, 0.935195923, 0.913055420,
    0.890090942, 0.866363525, 0.841949463, 0.816864014,
    0.791213989, 0.765029907, 0.738372803, 0.711318970,
    0.683914185, 0.656219482, 0.628295898, 0.600219727,
    0.572036743, 0.543823242, 0.515609741, 0.487472534,
    0.459472656, 0.431655884, 0.404083252, 0.376800537,
    0.349868774, 0.323318481, 0.297210693, 0.271591187,
    0.246505737, 0.221984863, 0.198059082, 0.174789429,
    0.152206421, 0.130310059, 0.109161377, 0.088775635,
    0.069168091, 0.050354004, 0.032379150, 0.015228271,
    -0.001068115, -0.016510010, -0.031082153, -0.044784546,
    -0.057617187, -0.069595337, -0.080688477, -0.090927124,
    0.100311279, 0.108856201, 0.116577148, 0.123474121,
    0.129577637, 0.134887695, 0.139450073, 0.143264771,
    0.146362305, 0.148773193, 0.150497437, 0.151596069,
    0.152069092, 0.151962280, 0.151306152, 0.150115967,
    0.148422241, 0.146255493, 0.143676758, 0.140670776,
    0.137298584, 0.133590698, 0.129562378, 0.125259399,
    0.120697021, 0.115921021, 0.110946655, 0.105819702,
    0.100540161, 0.095169067, 0.089706421, 0.084182739,
    0.078628540, 0.073059082, 0.067520142, 0.061996460,
    0.056533813, 0.051132202, 0.045837402, 0.040634155,
    0.035552979, 0.030609131, 0.025817871, 0.021179199,
    0.016708374, 0.012420654, 0.008316040, 0.004394531,
    0.000686646, -0.002822876, -0.006134033, -0.009231567,
    -0.012115479, -0.014801025, -0.017257690, -0.019531250,
    -0.021575928, -0.023422241, -0.025085449, -0.026535034,
    -0.027801514, -0.028884888, -0.029785156, -0.030517578,
    0.031082153, 0.031478882, 0.031738281, 0.031845093,
    0.031814575, 0.031661987, 0.031387329, 0.031005859,
    0.030532837, 0.029937744, 0.029281616, 0.028533936,
    0.027725220, 0.026840210, 0.025909424, 0.024932861,
    0.023910522, 0.022857666, 0.021789551, 0.020690918,
    0.019577026, 0.018463135, 0.017349243, 0.016235352,
    0.015121460, 0.014022827, 0.012939453, 0.011886597,
    0.010848999, 0.009841919, 0.008865356, 0.007919312,
    0.007003784, 0.006118774, 0.005294800, 0.004486084,
    0.003723145, 0.003005981, 0.002334595, 0.001693726,
    0.001098633, 0.000549316, 0.000030518, -0.000442505,
    -0.000869751, -0.001266479, -0.001617432, -0.001937866,
    -0.002227783, -0.002487183, -0.002700806, -0.002883911,
    -0.003051758, -0.003173828, -0.003280640, -0.003372192,
    -0.003417969, -0.003463745, -0.003479004, -0.003479004,
    -0.003463745, -0.003433228, -0.003387451, -0.003326416,
    0.003250122, 0.003173828, 0.003082275, 0.002990723,
    0.002899170, 0.002792358, 0.002685547, 0.002578735,
    0.002456665, 0.002349854, 0.002243042, 0.002120972,
    0.002014160, 0.001907349, 0.001785278, 0.001693726,
    0.001586914, 0.001480103, 0.001388550, 0.001296997,
    0.001205444, 0.001113892, 0.001037598, 0.000961304,
    0.000885010, 0.000808716, 0.000747681, 0.000686646,
    0.000625610, 0.000579834, 0.000534058, 0.000473022,
    0.000442505, 0.000396729, 0.000366211, 0.000320435,
    0.000289917, 0.000259399, 0.000244141, 0.000213623,
    0.000198364, 0.000167847, 0.000152588, 0.000137329,
    0.000122070, 0.000106812, 0.000106812, 0.000091553,
    0.000076294, 0.000076294, 0.000061035, 0.000061035,
    0.000045776, 0.000045776, 0.000030518, 0.000030518,
    0.000030518, 0.000030518, 0.000015259, 0.000015259,
    0.000015259, 0.000015259, 0.000015259, 0.000015259
};

// ISO/IEC 11172-3 Table B.2a (the reference source alloc_0): 27 subbands carry
// allocations; per band, the allocation value indexes the class
// (steps, code bits, linear-or-levels, requantization constants).
static const MpegLayer2Alloc kLayer2Alloc0[32][16] = {
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {7, 3, 3, 2}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}, {32767, 15, 3, 15}, {65535, 16, 3, 16}}, // band 0
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {7, 3, 3, 2}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}, {32767, 15, 3, 15}, {65535, 16, 3, 16}}, // band 1
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {7, 3, 3, 2}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}, {32767, 15, 3, 15}, {65535, 16, 3, 16}}, // band 2
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 3
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 4
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 5
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 6
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 7
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 8
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 9
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 10
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 11
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 12
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 13
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 14
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 15
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 16
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 17
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 18
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 19
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 20
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 21
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 22
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 23
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 24
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 25
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 26
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
};

// ISO/IEC 11172-3 Table B.2b (the reference source alloc_1): 30 subbands carry
// allocations; per band, the allocation value indexes the class
// (steps, code bits, linear-or-levels, requantization constants).
static const MpegLayer2Alloc kLayer2Alloc1[32][16] = {
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {7, 3, 3, 2}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}, {32767, 15, 3, 15}, {65535, 16, 3, 16}}, // band 0
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {7, 3, 3, 2}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}, {32767, 15, 3, 15}, {65535, 16, 3, 16}}, // band 1
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {7, 3, 3, 2}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}, {32767, 15, 3, 15}, {65535, 16, 3, 16}}, // band 2
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 3
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 4
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 5
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 6
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 7
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 8
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 9
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {65535, 16, 3, 16}}, // band 10
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 11
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 12
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 13
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 14
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 15
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 16
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 17
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 18
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 19
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 20
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 21
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 22
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 23
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 24
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 25
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 26
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 27
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 28
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {65535, 16, 3, 16}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 29
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
};

// ISO/IEC 11172-3 Table B.2c (the reference source alloc_2): 8 subbands carry
// allocations; per band, the allocation value indexes the class
// (steps, code bits, linear-or-levels, requantization constants).
static const MpegLayer2Alloc kLayer2Alloc2[32][16] = {
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}, {32767, 15, 3, 15}}, // band 0
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}, {32767, 15, 3, 15}}, // band 1
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 2
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 3
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 4
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 5
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 6
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 7
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
};

// ISO/IEC 11172-3 Table B.2d (the reference source alloc_3): 12 subbands carry
// allocations; per band, the allocation value indexes the class
// (steps, code bits, linear-or-levels, requantization constants).
static const MpegLayer2Alloc kLayer2Alloc3[32][16] = {
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}, {32767, 15, 3, 15}}, // band 0
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}, {32767, 15, 3, 15}}, // band 1
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 2
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 3
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 4
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 5
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 6
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 7
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 8
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 9
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 10
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 11
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
};

// ISO/IEC 13818-3's Layer II allocation table for the low-sampling-
// frequency extension (the reference's fifth table): thirty subbands
// carry allocations — bands 0-3 the full 4-bit classes, bands 4-10
// the 3-bit classes, bands 11-29 only the grouped classes — selected
// for every MPEG-2/2.5 stream whatever its rate and bitrate.
static const MpegLayer2Alloc kLayer2Alloc4[32][16] = {
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}}, // band 0
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}}, // band 1
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}}, // band 2
    {{0, 4, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {7, 3, 3, 2}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {255, 8, 3, 8}, {511, 9, 3, 9}, {1023, 10, 3, 10}, {2047, 11, 3, 11}, {4095, 12, 3, 12}, {8191, 13, 3, 13}, {16383, 14, 3, 14}}, // band 3
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 4
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 5
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 6
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 7
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 8
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 9
    {{0, 3, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {15, 4, 3, 4}, {31, 5, 3, 5}, {63, 6, 3, 6}, {127, 7, 3, 7}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 10
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 11
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 12
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 13
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 14
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 15
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 16
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 17
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 18
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 19
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 20
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 21
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 22
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 23
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 24
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 25
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 26
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 27
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 28
    {{0, 2, 0, 0}, {3, 5, 1, 0}, {5, 7, 1, 1}, {9, 10, 1, 3}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 29
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 30
    {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, // band 31
};

// --- the MPEG audio frame walk and Layers I/II decode -----------------------
//
// The bitstream rules, the dequantization formulas and the subband synthesis
// follow ISO/IEC 11172-3 §2.4.3 and Annex B as the ISO reference source
// (dist10) implements them: the allocation tables of Table B.2a-d, the
// quantizer classes of Table B.4, the scalefactor selection of Table B.5,
// the requantization constants the reference keeps in c[] and d[], and the
// synthesis's matrix (computed, quantized as the reference quantizes it),
// ring of 1024 and window of 512. Layer III is refused: its own piece.

/// Reads the stream's bits, MSB first, and says when it has run out.
struct MpegBits {
    const uint8_t* data = nullptr;
    std::size_t size = 0;
    std::size_t pos = 0;      ///< bits consumed
    bool over = false;

    uint32_t read(unsigned n) {
        uint32_t value = 0;
        for (unsigned i = 0; i < n; ++i) {
            const std::size_t byte = pos >> 3;
            if (byte >= size) {
                over = true;
                pos += n - i;
                return value;
            }
            value = (value << 1) | ((data[byte] >> (7 - (pos & 7))) & 1u);
            ++pos;
        }
        return value;
    }
};

/// The per-frame header fields the decoder needs, read again from the
/// frame's own four bytes (the walk has the spans; this has the tables).
struct MpegFrameHeader {
    unsigned layer = 0;          ///< 1, 2 or 3
    unsigned bitrate_kbps = 0;
    unsigned samplerate_hz = 0;
    unsigned stereo = 1;         ///< 1 mono, 2 the stereo modes
    unsigned mode = 3;           ///< the header's channel mode
    unsigned mode_ext = 0;
    bool crc = false;
    bool lsf = false;            ///< MPEG-2/2.5 (the low-sampling-frequency extension)
};

bool read_mpeg_frame_header(const uint8_t* data, std::size_t size,
                            std::size_t offset, MpegFrameHeader& out) {
    if (offset + 4 > size) return false;
    const uint8_t b0 = data[offset], b1 = data[offset + 1], b2 = data[offset + 2],
                  b3 = data[offset + 3];
    if (b0 != 0xFF || (b1 & 0xE0) != 0xE0) return false;
    const unsigned version_bits = (b1 >> 3) & 0x03;
    const unsigned layer_bits = (b1 >> 1) & 0x03;
    if (version_bits == 1 || layer_bits == 0) return false;   // the reserved version
    // The bitrate tables (ISO/IEC 11172-3 §2.4.2.3, 13818-3 §2.4.2.3),
    // indexed [version_group][layer][index] as Mp3Container folds them:
    // MPEG-1 alone, MPEG-2 and MPEG-2.5 sharing one table.
    static const uint32_t kBitrate[2][3][16] = {
        {{0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448, 0},
         {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 0},
         {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0}},
        {{0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256, 0},
         {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0},
         {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0}},
    };
    // The samplerate table, indexed [version][index]: MPEG-2 is half
    // MPEG-1, MPEG-2.5 is a quarter.
    static const uint32_t kHertz[3][3] = {
        {44100, 48000, 32000},   // MPEG-1
        {22050, 24000, 16000},   // MPEG-2
        {11025, 12000, 8000},    // MPEG-2.5
    };
    const unsigned bitrate_index = (b2 >> 4) & 0x0F;
    const unsigned samplerate_index = (b2 >> 2) & 0x03;
    if (bitrate_index == 0 || bitrate_index == 15 || samplerate_index == 3) return false;
    const unsigned version_group = version_bits == 3 ? 0 : 1;
    const unsigned version_index = version_bits == 3 ? 0 : (version_bits == 2 ? 1 : 2);
    out.layer = layer_bits == 3 ? 1 : (layer_bits == 2 ? 2 : 3);
    out.bitrate_kbps = kBitrate[version_group][out.layer - 1][bitrate_index];
    out.samplerate_hz = kHertz[version_index][samplerate_index];
    out.lsf = version_bits != 3;
    out.mode = (b3 >> 6) & 0x03;
    out.mode_ext = (b3 >> 4) & 0x03;
    out.stereo = out.mode == 3 ? 1 : 2;
    out.crc = (b1 & 0x01) == 0;
    return true;
}

/// The requantization constants the reference keeps in c[] and d[].
const double kRequantC[17] = {1.33333333333, 1.60000000000, 1.14285714286,
                              1.77777777777, 1.06666666666, 1.03225806452,
                              1.01587301587, 1.00787401575, 1.00392156863,
                              1.00195694716, 1.00097751711, 1.00048851979,
                              1.00024420024, 1.00012208522, 1.00006103888,
                              1.00003051851, 1.00001525902};
const double kRequantD[17] = {0.500000000, 0.500000000, 0.250000000, 0.500000000,
                              0.125000000, 0.062500000, 0.031250000, 0.015625000,
                              0.007812500, 0.003906250, 0.001953125, 0.0009765625,
                              0.00048828125, 0.00024414063, 0.00012207031,
                              0.00006103516, 0.00003051758};

/// The scalefactor multipliers: 2 to the power of one minus a third of the
/// index, and effectively nothing for the unallocated bands' index 63.
const double kScaleMultiple[64] = {
    2.00000000000000, 1.58740105196820, 1.25992104989487,
    1.00000000000000, 0.79370052598410, 0.62996052494744, 0.50000000000000,
    0.39685026299205, 0.31498026247372, 0.25000000000000, 0.19842513149602,
    0.15749013123686, 0.12500000000000, 0.09921256574801, 0.07874506561843,
    0.06250000000000, 0.04960628287401, 0.03937253280921, 0.03125000000000,
    0.02480314143700, 0.01968626640461, 0.01562500000000, 0.01240157071850,
    0.00984313320230, 0.00781250000000, 0.00620078535925, 0.00492156660115,
    0.00390625000000, 0.00310039267963, 0.00246078330058, 0.00195312500000,
    0.00155019633981, 0.00123039165029, 0.00097656250000, 0.00077509816991,
    0.00061519582514, 0.00048828125000, 0.00038754908495, 0.00030759791257,
    0.00024414062500, 0.00019377454248, 0.00015379895629, 0.00012207031250,
    0.00009688727124, 0.00007689947814, 0.00006103515625, 0.00004844363562,
    0.00003844973907, 0.00003051757813, 0.00002422181781, 0.00001922486954,
    0.00001525878906, 0.00001211090890, 0.00000961243477, 0.00000762939453,
    0.00000605545445, 0.00000480621738, 0.00000381469727, 0.00000302772723,
    0.00000240310869, 0.00000190734863, 0.00000151386361, 0.00000120155435,
    1e-20};

/// The joint stereo bands' shared-allocation boundary per mode extension
/// (the reference's js_bound table, layers I and II).
const unsigned kJsBound[2][4] = {{4, 8, 12, 16}, {4, 8, 12, 16}};

/// The subband synthesis state: each channel's own ring of 1024, with the
/// offset the channels share, carried across frames.
struct MpegSynth {
    double ring[2][1024] = {};
    int offset = 64;
};

/// The synthesis matrix, computed once and quantized as the reference
/// quantizes it (to whole multiples of 1e-9, half away from zero).
const double (&mpeg_synthesis_matrix())[64][32] {
    static double table[64][32];
    static const bool built = [] {
        constexpr double kPi = 3.14159265358979;
        for (unsigned i = 0; i < 64; ++i)
            for (unsigned k = 0; k < 32; ++k) {
                const double v = 1e9 * std::cos((kPi / 64 * i + kPi / 4) * (2 * k + 1));
                double integral = 0;
                if (v >= 0) {
                    std::modf(v + 0.5, &integral);
                } else {
                    std::modf(v - 0.5, &integral);
                }
                table[i][k] = integral * 1e-9;
            }
        return true;
    }();
    (void)built;
    return table;
}

/// One granule's 32 subband samples become 32 PCM samples. The caller shifts
/// the ring once per granule (the reference shifts it in the channel 0 call).
void mpeg_synth_block(MpegSynth& synth, unsigned channel, const double band[32],
                      double out[32]) {
    const auto& filter = mpeg_synthesis_matrix();
    double* const base = synth.ring[channel] + synth.offset;
    for (unsigned i = 0; i < 64; ++i) {
        double sum = 0;
        for (unsigned k = 0; k < 32; ++k) sum += band[k] * filter[i][k];
        base[i] = sum;
    }
    for (unsigned j = 0; j < 32; ++j) {
        double sum = 0;
        for (unsigned q = 0; q < 16; ++q) {
            const unsigned k = j + (q << 5);
            sum += kSynthesisWindow[k] *
                   synth.ring[channel][(k + (((q + 1) >> 1) << 6) + synth.offset) & 0x3FF];
        }
        out[j] = sum;
    }
}

/// The Layer I dequantization: the inverted-MSB mantissa, the half-step,
/// the 2^n/(2^n-1) gain (the reference's own formula).
double mpeg_layer1_dequant(uint32_t raw, unsigned nb) {
    const double base = ((raw >> (nb - 1)) & 1u) ? 0.0 : -1.0;
    const double fraction =
        base + double(raw & ((1u << (nb - 1)) - 1u)) / double(1u << (nb - 1));
    return (fraction + 1.0 / double(1u << (nb - 1))) *
           double(1u << nb) / double((1u << nb) - 1u);
}

/// The Layer II dequantization: the same shape, through the class's own
/// requantization constants (the reference's s = s' * c + d, in its order).
double mpeg_layer2_dequant(uint32_t raw, const MpegLayer2Alloc& klass) {
    unsigned x = 0;
    while ((1u << x) < klass.steps) ++x;
    const double base = ((raw >> (x - 1)) & 1u) ? 0.0 : -1.0;
    double fraction = base + double(raw & ((1u << (x - 1)) - 1u)) / double(1u << (x - 1));
    return (fraction + kRequantD[klass.quant]) * kRequantC[klass.quant];
}

/// One granule: the two channels' 32 subband samples become PCM, the
/// channels' blocks appended ch0-then-ch1.
struct MpegGranule {
    double samples[2][32];
};

/// Decodes one Layer I frame: twelve granules, one sample per band per
/// channel, one scalefactor per allocated band.
bool decode_mpeg_layer1_frame(const uint8_t* data,
                              std::size_t offset, std::size_t frame_size,
                              const MpegFrameHeader& header,
                              std::vector<MpegGranule>& granules,
                              std::string& error) {
    MpegBits bits;
    bits.data = data + offset + 4 + (header.crc ? 2 : 0);
    bits.size = frame_size - 4 - (header.crc ? 2 : 0);
    const unsigned sblimit = 32;
    const unsigned jsbound = header.mode == 1 ? kJsBound[0][header.mode_ext] : sblimit;
    unsigned alloc[2][32] = {};
    for (unsigned i = 0; i < jsbound; ++i)
        for (unsigned ch = 0; ch < header.stereo; ++ch) alloc[ch][i] = bits.read(4);
    for (unsigned i = jsbound; i < sblimit; ++i) {
        const unsigned shared = bits.read(4);
        for (unsigned ch = 0; ch < header.stereo; ++ch) alloc[ch][i] = shared;
    }
    if (bits.over) {
        error = "a Layer I frame's allocations run past its bytes";
        return false;
    }
    double scale[2][32];
    for (unsigned ch = 0; ch < header.stereo; ++ch)
        for (unsigned i = 0; i < sblimit; ++i)
            scale[ch][i] = alloc[ch][i] ? double(bits.read(6)) : 63.0;
    if (bits.over) {
        error = "a Layer I frame's scalefactors run past its bytes";
        return false;
    }
    for (unsigned z = 0; z < 12; ++z) {
        MpegGranule granule;
        for (unsigned ch = 0; ch < 2; ++ch)
            for (unsigned i = 0; i < 32; ++i) granule.samples[ch][i] = 0.0;
        for (unsigned i = 0; i < sblimit; ++i)
            for (unsigned ch = 0; ch < header.stereo; ++ch) {
                if (!alloc[ch][i]) continue;
                granule.samples[ch][i] =
                    mpeg_layer1_dequant(bits.read(alloc[ch][i] + 1), alloc[ch][i] + 1) *
                    kScaleMultiple[unsigned(scale[ch][i])];
            }
        if (bits.over) {
            error = "a Layer I frame's samples run past its bytes";
            return false;
        }
        granules.push_back(granule);
    }
    return true;
}

/// Decodes one Layer II frame: the reference's twelve z-columns of three
/// granules, z-major in both the stream and the granule order.
bool decode_mpeg_layer2_frame(const uint8_t* data,
                              std::size_t offset, std::size_t frame_size,
                              const MpegFrameHeader& header,
                              std::vector<MpegGranule>& granules,
                              std::string& error) {
    MpegBits bits;
    bits.data = data + offset + 4 + (header.crc ? 2 : 0);
    bits.size = frame_size - 4 - (header.crc ? 2 : 0);
    // The allocation table the per-channel bitrate names (§2.4.3.2's rules,
    // the reference's pick_table).
    const double sfrq = header.samplerate_hz / 1000.0;
    const unsigned br_per_ch = header.bitrate_kbps / header.stereo;
    // The low-sampling-frequency extension selects the fifth table for
    // every MPEG-2/2.5 stream (13818-3 §2.4.3.2's rule, as FFmpeg's
    // ff_mpa_l2_select_table states it); the four tables above are
    // MPEG-1's, picked by rate and per-channel bitrate.
    unsigned table = 0;
    if (header.lsf)
        table = 4;
    else if ((sfrq == 48.0 && br_per_ch >= 56) || (br_per_ch >= 56 && br_per_ch <= 80))
        table = 0;
    else if (sfrq != 48.0 && br_per_ch >= 96)
        table = 1;
    else if (sfrq != 32.0 && br_per_ch <= 48)
        table = 2;
    else
        table = 3;
    static const unsigned kSblimit[5] = {27, 30, 8, 12, 30};
    const unsigned sblimit = kSblimit[table];
    const unsigned jsbound = header.mode == 1 ? kJsBound[1][header.mode_ext] : sblimit;
    const MpegLayer2Alloc (*alloc_table)[16] = nullptr;
    switch (table) {
        case 0: alloc_table = kLayer2Alloc0; break;
        case 1: alloc_table = kLayer2Alloc1; break;
        case 2: alloc_table = kLayer2Alloc2; break;
        case 4: alloc_table = kLayer2Alloc4; break;
        default: alloc_table = kLayer2Alloc3; break;
    }
    unsigned alloc[2][32] = {};
    for (unsigned i = 0; i < jsbound; ++i)
        for (unsigned ch = 0; ch < header.stereo; ++ch)
            alloc[ch][i] = bits.read(alloc_table[i][0].bits);
    for (unsigned i = jsbound; i < sblimit; ++i) {
        const unsigned shared = bits.read(alloc_table[i][0].bits);
        for (unsigned ch = 0; ch < header.stereo; ++ch) alloc[ch][i] = shared;
    }
    if (bits.over) {
        error = "a Layer II frame's allocations run past its bytes";
        return false;
    }
    // The scalefactor selection: two bits per allocated band for the whole
    // frame first, then the factors the patterns of Table B.5 name (all
    // three, the ends, or one for all) — two passes, as the stream lays
    // them out.
    unsigned scfsi_bits[2][32];
    for (unsigned i = 0; i < sblimit; ++i)
        for (unsigned ch = 0; ch < header.stereo; ++ch)
            scfsi_bits[ch][i] = alloc[ch][i] ? bits.read(2) : 4;
    if (bits.over) {
        error = "a Layer II frame's scalefactor selections run past its bytes";
        return false;
    }
    unsigned scale_index[2][32][3];
    for (unsigned i = 0; i < sblimit; ++i)
        for (unsigned ch = 0; ch < header.stereo; ++ch) {
            uint32_t a = 63, b = 63, c = 63;
            if (alloc[ch][i]) {
                switch (scfsi_bits[ch][i]) {
                    case 0: a = bits.read(6); b = bits.read(6); c = bits.read(6); break;
                    case 1: a = bits.read(6); b = a; c = bits.read(6); break;
                    case 2: a = bits.read(6); b = a; c = a; break;
                    default: a = bits.read(6); b = bits.read(6); c = b; break;
                }
            }
            scale_index[ch][i][0] = a;
            scale_index[ch][i][1] = b;
            scale_index[ch][i][2] = c;
        }
    if (bits.over) {
        error = "a Layer II frame's scalefactors run past its bytes";
        return false;
    }
    // The samples: twelve z-columns, each carrying the three groups' samples
    // per band (the linear classes as three codes, the grouped classes as
    // one code unpacked); the column's granules share the scalefactor group
    // the reference's denormalize names (z >> 2).
    for (unsigned z = 0; z < 12; ++z) {
        double column[2][32][3] = {};
        for (unsigned i = 0; i < sblimit; ++i)
            for (unsigned ch = 0; ch < ((i < jsbound) ? header.stereo : 1u); ++ch) {
                const unsigned value = alloc[ch][i];
                if (!value) continue;
                const MpegLayer2Alloc& klass = alloc_table[i][value];
                if (klass.group == 3) {
                    for (unsigned g = 0; g < 3; ++g)
                        column[ch][i][g] = mpeg_layer2_dequant(bits.read(klass.bits), klass);
                } else {
                    // The grouped class: one code carrying the three groups'
                    // samples base-steps, least significant first.
                    uint32_t code = bits.read(klass.bits);
                    for (unsigned g = 0; g < 3; ++g) {
                        column[ch][i][g] = mpeg_layer2_dequant(code % klass.steps, klass);
                        code /= klass.steps;
                    }
                }
            }
        if (bits.over) {
            error = "a Layer II frame's samples run past its bytes";
            return false;
        }
        // The joint stereo bands above the boundary copy channel 0's samples.
        if (header.stereo == 2)
            for (unsigned i = jsbound; i < sblimit; ++i)
                for (unsigned g = 0; g < 3; ++g) column[1][i][g] = column[0][i][g];
        const unsigned scale_group = z >> 2;
        for (unsigned g = 0; g < 3; ++g) {
            MpegGranule granule;
            for (unsigned ch = 0; ch < 2; ++ch)
                for (unsigned i = 0; i < 32; ++i) {
                    granule.samples[ch][i] = 0.0;
                    if (i < sblimit && alloc[ch][i])
                        granule.samples[ch][i] =
                            column[ch][i][g] * kScaleMultiple[scale_index[ch][i][scale_group]];
                }
            granules.push_back(granule);
        }
    }
    return true;
}


/// MPEG audio Layer III at MPEG-1 rates (the MPEG-2/2.5 low-sampling
/// extension of the same layer stays refused): side information, the bit
/// reservoir, Huffman decoding, requantization, mid/side and intensity
/// stereo, alias reduction and the IMDCT hybrid into the same synthesis
/// the layers above use. The structure follows the ISO reference decoder
/// (dist10) as mpg123 spells the same algorithm; every table below is the
/// reference's published numbers.
///
/// The Huffman codebooks in the reference's tree form: a negative entry
/// steps one node forward on a zero bit and back by its magnitude on a
/// one bit; a non-negative entry is a leaf packing x and y in its low
/// nibbles. Tables 0, 4 and 14 are empty (a pair there decodes to zero
/// and reads no bits).
static const short kL3Tab0[1] = {
    0
};
static const short kL3Tab1[7] = {
    -5, -3, -1, 17, 1, 16, 0
};
static const short kL3Tab2[17] = {
    -15, -11, -9, -5, -3, -1, 34, 2, 18, -1,
    33, 32, 17, -1, 1, 16, 0
};
static const short kL3Tab3[17] = {
    -13, -11, -9, -5, -3, -1, 34, 2, 18, -1,
    33, 32, 16, 17, -1, 1, 0
};
static const short kL3Tab4[1] = {
    0
};
static const short kL3Tab5[31] = {
    -29, -25, -23, -15, -7, -5, -3, -1, 51, 35,
    50, 49, -3, -1, 19, 3, -1, 48, 34, -3,
    -1, 18, 33, -1, 2, 32, 17, -1, 1, 16,
    0
};
static const short kL3Tab6[31] = {
    -25, -19, -13, -9, -5, -3, -1, 51, 3, 35,
    -1, 50, 48, -1, 19, 49, -3, -1, 34, 2,
    18, -3, -1, 33, 32, 1, -1, 17, -1, 16,
    0
};
static const short kL3Tab7[71] = {
    -69, -65, -57, -39, -29, -17, -11, -7, -3, -1,
    85, 69, -1, 84, 83, -1, 53, 68, -3, -1,
    37, 82, 21, -5, -1, 81, -1, 5, 52, -1,
    80, -1, 67, 51, -5, -3, -1, 36, 66, 20,
    -1, 65, 64, -11, -7, -3, -1, 4, 35, -1,
    50, 3, -1, 19, 49, -3, -1, 48, 34, 18,
    -5, -1, 33, -1, 2, 32, 17, -1, 1, 16,
    0
};
static const short kL3Tab8[71] = {
    -65, -63, -59, -45, -31, -19, -13, -7, -5, -3,
    -1, 85, 84, 69, 83, -3, -1, 53, 68, 37,
    -3, -1, 82, 5, 21, -5, -1, 81, -1, 52,
    67, -3, -1, 80, 51, 36, -5, -3, -1, 66,
    20, 65, -3, -1, 4, 64, -1, 35, 50, -9,
    -7, -3, -1, 19, 49, -1, 3, 48, 34, -1,
    2, 32, -1, 18, 33, 17, -3, -1, 1, 16,
    0
};
static const short kL3Tab9[71] = {
    -63, -53, -41, -29, -19, -11, -5, -3, -1, 85,
    69, 53, -1, 83, -1, 84, 5, -3, -1, 68,
    37, -1, 82, 21, -3, -1, 81, 52, -1, 67,
    -1, 80, 4, -7, -3, -1, 36, 66, -1, 51,
    64, -1, 20, 65, -5, -3, -1, 35, 50, 19,
    -1, 49, -1, 3, 48, -5, -3, -1, 34, 2,
    18, -1, 33, 32, -3, -1, 17, 1, -1, 16,
    0
};
static const short kL3Tab10[127] = {
    -125, -121, -111, -83, -55, -35, -21, -13, -7, -3,
    -1, 119, 103, -1, 118, 87, -3, -1, 117, 102,
    71, -3, -1, 116, 86, -1, 101, 55, -9, -3,
    -1, 115, 70, -3, -1, 85, 84, 99, -1, 39,
    114, -11, -5, -3, -1, 100, 7, 112, -1, 98,
    -1, 69, 53, -5, -1, 6, -1, 83, 68, 23,
    -17, -5, -1, 113, -1, 54, 38, -5, -3, -1,
    37, 82, 21, -1, 81, -1, 52, 67, -3, -1,
    22, 97, -1, 96, -1, 5, 80, -19, -11, -7,
    -3, -1, 36, 66, -1, 51, 4, -1, 20, 65,
    -3, -1, 64, 35, -1, 50, 3, -3, -1, 19,
    49, -1, 48, 34, -7, -3, -1, 18, 33, -1,
    2, 32, 17, -1, 1, 16, 0
};
static const short kL3Tab11[127] = {
    -121, -113, -89, -59, -43, -27, -17, -7, -3, -1,
    119, 103, -1, 118, 117, -3, -1, 102, 71, -1,
    116, -1, 87, 85, -5, -3, -1, 86, 101, 55,
    -1, 115, 70, -9, -7, -3, -1, 69, 84, -1,
    53, 83, 39, -1, 114, -1, 100, 7, -5, -1,
    113, -1, 23, 112, -3, -1, 54, 99, -1, 96,
    -1, 68, 37, -13, -7, -5, -3, -1, 82, 5,
    21, 98, -3, -1, 38, 6, 22, -5, -1, 97,
    -1, 81, 52, -5, -1, 80, -1, 67, 51, -1,
    36, 66, -15, -11, -7, -3, -1, 20, 65, -1,
    4, 64, -1, 35, 50, -1, 19, 49, -5, -3,
    -1, 3, 48, 34, 33, -5, -1, 18, -1, 2,
    32, 17, -3, -1, 1, 16, 0
};
static const short kL3Tab12[127] = {
    -115, -99, -73, -45, -27, -17, -9, -5, -3, -1,
    119, 103, 118, -1, 87, 117, -3, -1, 102, 71,
    -1, 116, 101, -3, -1, 86, 55, -3, -1, 115,
    85, 39, -7, -3, -1, 114, 70, -1, 100, 23,
    -5, -1, 113, -1, 7, 112, -1, 54, 99, -13,
    -9, -3, -1, 69, 84, -1, 68, -1, 6, 5,
    -1, 38, 98, -5, -1, 97, -1, 22, 96, -3,
    -1, 53, 83, -1, 37, 82, -17, -7, -3, -1,
    21, 81, -1, 52, 67, -5, -3, -1, 80, 4,
    36, -1, 66, 20, -3, -1, 51, 65, -1, 35,
    50, -11, -7, -5, -3, -1, 64, 3, 48, 19,
    -1, 49, 34, -1, 18, 33, -7, -5, -3, -1,
    2, 32, 0, 17, -1, 1, 16
};
static const short kL3Tab13[511] = {
    -509, -503, -475, -405, -333, -265, -205, -153, -115, -83,
    -53, -35, -21, -13, -9, -7, -5, -3, -1, 254,
    252, 253, 237, 255, -1, 239, 223, -3, -1, 238,
    207, -1, 222, 191, -9, -3, -1, 251, 206, -1,
    220, -1, 175, 233, -1, 236, 221, -9, -5, -3,
    -1, 250, 205, 190, -1, 235, 159, -3, -1, 249,
    234, -1, 189, 219, -17, -9, -3, -1, 143, 248,
    -1, 204, -1, 174, 158, -5, -1, 142, -1, 127,
    126, 247, -5, -1, 218, -1, 173, 188, -3, -1,
    203, 246, 111, -15, -7, -3, -1, 232, 95, -1,
    157, 217, -3, -1, 245, 231, -1, 172, 187, -9,
    -3, -1, 79, 244, -3, -1, 202, 230, 243, -1,
    63, -1, 141, 216, -21, -9, -3, -1, 47, 242,
    -3, -1, 110, 156, 15, -5, -3, -1, 201, 94,
    171, -3, -1, 125, 215, 78, -11, -5, -3, -1,
    200, 214, 62, -1, 185, -1, 155, 170, -1, 31,
    241, -23, -13, -5, -1, 240, -1, 186, 229, -3,
    -1, 228, 140, -1, 109, 227, -5, -1, 226, -1,
    46, 14, -1, 30, 225, -15, -7, -3, -1, 224,
    93, -1, 213, 124, -3, -1, 199, 77, -1, 139,
    184, -7, -3, -1, 212, 154, -1, 169, 108, -1,
    198, 61, -37, -21, -9, -5, -3, -1, 211, 123,
    45, -1, 210, 29, -5, -1, 183, -1, 92, 197,
    -3, -1, 153, 122, 195, -7, -5, -3, -1, 167,
    151, 75, 209, -3, -1, 13, 208, -1, 138, 168,
    -11, -7, -3, -1, 76, 196, -1, 107, 182, -1,
    60, 44, -3, -1, 194, 91, -3, -1, 181, 137,
    28, -43, -23, -11, -5, -1, 193, -1, 152, 12,
    -1, 192, -1, 180, 106, -5, -3, -1, 166, 121,
    59, -1, 179, -1, 136, 90, -11, -5, -1, 43,
    -1, 165, 105, -1, 164, -1, 120, 135, -5, -1,
    148, -1, 119, 118, 178, -11, -3, -1, 27, 177,
    -3, -1, 11, 176, -1, 150, 74, -7, -3, -1,
    58, 163, -1, 89, 149, -1, 42, 162, -47, -23,
    -9, -3, -1, 26, 161, -3, -1, 10, 104, 160,
    -5, -3, -1, 134, 73, 147, -3, -1, 57, 88,
    -1, 133, 103, -9, -3, -1, 41, 146, -3, -1,
    87, 117, 56, -5, -1, 131, -1, 102, 71, -3,
    -1, 116, 86, -1, 101, 115, -11, -3, -1, 25,
    145, -3, -1, 9, 144, -1, 72, 132, -7, -5,
    -1, 114, -1, 70, 100, 40, -1, 130, 24, -41,
    -27, -11, -5, -3, -1, 55, 39, 23, -1, 113,
    -1, 85, 7, -7, -3, -1, 112, 54, -1, 99,
    69, -3, -1, 84, 38, -1, 98, 53, -5, -1,
    129, -1, 8, 128, -3, -1, 22, 97, -1, 6,
    96, -13, -9, -5, -3, -1, 83, 68, 37, -1,
    82, 5, -1, 21, 81, -7, -3, -1, 52, 67,
    -1, 80, 36, -3, -1, 66, 51, 20, -19, -11,
    -5, -1, 65, -1, 4, 64, -3, -1, 35, 50,
    19, -3, -1, 49, 3, -1, 48, 34, -3, -1,
    18, 33, -1, 2, 32, -3, -1, 17, 1, 16,
    0
};
static const short kL3Tab14[1] = {
    0
};
static const short kL3Tab15[511] = {
    -495, -445, -355, -263, -183, -115, -77, -43, -27, -13,
    -7, -3, -1, 255, 239, -1, 254, 223, -1, 238,
    -1, 253, 207, -7, -3, -1, 252, 222, -1, 237,
    191, -1, 251, -1, 206, 236, -7, -3, -1, 221,
    175, -1, 250, 190, -3, -1, 235, 205, -1, 220,
    159, -15, -7, -3, -1, 249, 234, -1, 189, 219,
    -3, -1, 143, 248, -1, 204, 158, -7, -3, -1,
    233, 127, -1, 247, 173, -3, -1, 218, 188, -1,
    111, -1, 174, 15, -19, -11, -3, -1, 203, 246,
    -3, -1, 142, 232, -1, 95, 157, -3, -1, 245,
    126, -1, 231, 172, -9, -3, -1, 202, 187, -3,
    -1, 217, 141, 79, -3, -1, 244, 63, -1, 243,
    216, -33, -17, -9, -3, -1, 230, 47, -1, 242,
    -1, 110, 240, -3, -1, 31, 241, -1, 156, 201,
    -7, -3, -1, 94, 171, -1, 186, 229, -3, -1,
    125, 215, -1, 78, 228, -15, -7, -3, -1, 140,
    200, -1, 62, 109, -3, -1, 214, 227, -1, 155,
    185, -7, -3, -1, 46, 170, -1, 226, 30, -5,
    -1, 225, -1, 14, 224, -1, 93, 213, -45, -25,
    -13, -7, -3, -1, 124, 199, -1, 77, 139, -1,
    212, -1, 184, 154, -7, -3, -1, 169, 108, -1,
    198, 61, -1, 211, 210, -9, -5, -3, -1, 45,
    13, 29, -1, 123, 183, -5, -1, 209, -1, 92,
    208, -1, 197, 138, -17, -7, -3, -1, 168, 76,
    -1, 196, 107, -5, -1, 182, -1, 153, 12, -1,
    60, 195, -9, -3, -1, 122, 167, -1, 166, -1,
    192, 11, -1, 194, -1, 44, 91, -55, -29, -15,
    -7, -3, -1, 181, 28, -1, 137, 152, -3, -1,
    193, 75, -1, 180, 106, -5, -3, -1, 59, 121,
    179, -3, -1, 151, 136, -1, 43, 90, -11, -5,
    -1, 178, -1, 165, 27, -1, 177, -1, 176, 105,
    -7, -3, -1, 150, 74, -1, 164, 120, -3, -1,
    135, 58, 163, -17, -7, -3, -1, 89, 149, -1,
    42, 162, -3, -1, 26, 161, -3, -1, 10, 160,
    104, -7, -3, -1, 134, 73, -1, 148, 57, -5,
    -1, 147, -1, 119, 9, -1, 88, 133, -53, -29,
    -13, -7, -3, -1, 41, 103, -1, 118, 146, -1,
    145, -1, 25, 144, -7, -3, -1, 72, 132, -1,
    87, 117, -3, -1, 56, 131, -1, 102, 71, -7,
    -3, -1, 40, 130, -1, 24, 129, -7, -3, -1,
    116, 8, -1, 128, 86, -3, -1, 101, 55, -1,
    115, 70, -17, -7, -3, -1, 39, 114, -1, 100,
    23, -3, -1, 85, 113, -3, -1, 7, 112, 54,
    -7, -3, -1, 99, 69, -1, 84, 38, -3, -1,
    98, 22, -3, -1, 6, 96, 53, -33, -19, -9,
    -5, -1, 97, -1, 83, 68, -1, 37, 82, -3,
    -1, 21, 81, -3, -1, 5, 80, 52, -7, -3,
    -1, 67, 36, -1, 66, 51, -1, 65, -1, 20,
    4, -9, -3, -1, 35, 50, -3, -1, 64, 3,
    19, -3, -1, 49, 48, 34, -9, -7, -3, -1,
    18, 33, -1, 2, 32, 17, -3, -1, 1, 16,
    0
};
static const short kL3Tab16[511] = {
    -509, -503, -461, -323, -103, -37, -27, -15, -7, -3,
    -1, 239, 254, -1, 223, 253, -3, -1, 207, 252,
    -1, 191, 251, -5, -1, 175, -1, 250, 159, -3,
    -1, 249, 248, 143, -7, -3, -1, 127, 247, -1,
    111, 246, 255, -9, -5, -3, -1, 95, 245, 79,
    -1, 244, 243, -53, -1, 240, -1, 63, -29, -19,
    -13, -7, -5, -1, 206, -1, 236, 221, 222, -1,
    233, -1, 234, 217, -1, 238, -1, 237, 235, -3,
    -1, 190, 205, -3, -1, 220, 219, 174, -11, -5,
    -1, 204, -1, 173, 218, -3, -1, 126, 172, 202,
    -5, -3, -1, 201, 125, 94, 189, 242, -93, -5,
    -3, -1, 47, 15, 31, -1, 241, -49, -25, -13,
    -5, -1, 158, -1, 188, 203, -3, -1, 142, 232,
    -1, 157, 231, -7, -3, -1, 187, 141, -1, 216,
    110, -1, 230, 156, -13, -7, -3, -1, 171, 186,
    -1, 229, 215, -1, 78, -1, 228, 140, -3, -1,
    200, 62, -1, 109, -1, 214, 155, -19, -11, -5,
    -3, -1, 185, 170, 225, -1, 212, -1, 184, 169,
    -5, -1, 123, -1, 183, 208, 227, -7, -3, -1,
    14, 224, -1, 93, 213, -3, -1, 124, 199, -1,
    77, 139, -75, -45, -27, -13, -7, -3, -1, 154,
    108, -1, 198, 61, -3, -1, 92, 197, 13, -7,
    -3, -1, 138, 168, -1, 153, 76, -3, -1, 182,
    122, 60, -11, -5, -3, -1, 91, 137, 28, -1,
    192, -1, 152, 121, -1, 226, -1, 46, 30, -15,
    -7, -3, -1, 211, 45, -1, 210, 209, -5, -1,
    59, -1, 151, 136, 29, -7, -3, -1, 196, 107,
    -1, 195, 167, -1, 44, -1, 194, 181, -23, -13,
    -7, -3, -1, 193, 12, -1, 75, 180, -3, -1,
    106, 166, 179, -5, -3, -1, 90, 165, 43, -1,
    178, 27, -13, -5, -1, 177, -1, 11, 176, -3,
    -1, 105, 150, -1, 74, 164, -5, -3, -1, 120,
    135, 163, -3, -1, 58, 89, 42, -97, -57, -33,
    -19, -11, -5, -3, -1, 149, 104, 161, -3, -1,
    134, 119, 148, -5, -3, -1, 73, 87, 103, 162,
    -5, -1, 26, -1, 10, 160, -3, -1, 57, 147,
    -1, 88, 133, -9, -3, -1, 41, 146, -3, -1,
    118, 9, 25, -5, -1, 145, -1, 144, 72, -3,
    -1, 132, 117, -1, 56, 131, -21, -11, -5, -3,
    -1, 102, 40, 130, -3, -1, 71, 116, 24, -3,
    -1, 129, 128, -3, -1, 8, 86, 55, -9, -5,
    -1, 115, -1, 101, 70, -1, 39, 114, -5, -3,
    -1, 100, 85, 7, 23, -23, -13, -5, -1, 113,
    -1, 112, 54, -3, -1, 99, 69, -1, 84, 38,
    -3, -1, 98, 22, -1, 97, -1, 6, 96, -9,
    -5, -1, 83, -1, 53, 68, -1, 37, 82, -1,
    81, -1, 21, 5, -33, -23, -13, -7, -3, -1,
    52, 67, -1, 80, 36, -3, -1, 66, 51, 20,
    -5, -1, 65, -1, 4, 64, -1, 35, 50, -3,
    -1, 19, 49, -3, -1, 3, 48, 34, -3, -1,
    18, 33, -1, 2, 32, -3, -1, 17, 1, 16,
    0
};
static const short kL3Tab17[511] = {
    -509, -503, -461, -323, -103, -37, -27, -15, -7, -3,
    -1, 239, 254, -1, 223, 253, -3, -1, 207, 252,
    -1, 191, 251, -5, -1, 175, -1, 250, 159, -3,
    -1, 249, 248, 143, -7, -3, -1, 127, 247, -1,
    111, 246, 255, -9, -5, -3, -1, 95, 245, 79,
    -1, 244, 243, -53, -1, 240, -1, 63, -29, -19,
    -13, -7, -5, -1, 206, -1, 236, 221, 222, -1,
    233, -1, 234, 217, -1, 238, -1, 237, 235, -3,
    -1, 190, 205, -3, -1, 220, 219, 174, -11, -5,
    -1, 204, -1, 173, 218, -3, -1, 126, 172, 202,
    -5, -3, -1, 201, 125, 94, 189, 242, -93, -5,
    -3, -1, 47, 15, 31, -1, 241, -49, -25, -13,
    -5, -1, 158, -1, 188, 203, -3, -1, 142, 232,
    -1, 157, 231, -7, -3, -1, 187, 141, -1, 216,
    110, -1, 230, 156, -13, -7, -3, -1, 171, 186,
    -1, 229, 215, -1, 78, -1, 228, 140, -3, -1,
    200, 62, -1, 109, -1, 214, 155, -19, -11, -5,
    -3, -1, 185, 170, 225, -1, 212, -1, 184, 169,
    -5, -1, 123, -1, 183, 208, 227, -7, -3, -1,
    14, 224, -1, 93, 213, -3, -1, 124, 199, -1,
    77, 139, -75, -45, -27, -13, -7, -3, -1, 154,
    108, -1, 198, 61, -3, -1, 92, 197, 13, -7,
    -3, -1, 138, 168, -1, 153, 76, -3, -1, 182,
    122, 60, -11, -5, -3, -1, 91, 137, 28, -1,
    192, -1, 152, 121, -1, 226, -1, 46, 30, -15,
    -7, -3, -1, 211, 45, -1, 210, 209, -5, -1,
    59, -1, 151, 136, 29, -7, -3, -1, 196, 107,
    -1, 195, 167, -1, 44, -1, 194, 181, -23, -13,
    -7, -3, -1, 193, 12, -1, 75, 180, -3, -1,
    106, 166, 179, -5, -3, -1, 90, 165, 43, -1,
    178, 27, -13, -5, -1, 177, -1, 11, 176, -3,
    -1, 105, 150, -1, 74, 164, -5, -3, -1, 120,
    135, 163, -3, -1, 58, 89, 42, -97, -57, -33,
    -19, -11, -5, -3, -1, 149, 104, 161, -3, -1,
    134, 119, 148, -5, -3, -1, 73, 87, 103, 162,
    -5, -1, 26, -1, 10, 160, -3, -1, 57, 147,
    -1, 88, 133, -9, -3, -1, 41, 146, -3, -1,
    118, 9, 25, -5, -1, 145, -1, 144, 72, -3,
    -1, 132, 117, -1, 56, 131, -21, -11, -5, -3,
    -1, 102, 40, 130, -3, -1, 71, 116, 24, -3,
    -1, 129, 128, -3, -1, 8, 86, 55, -9, -5,
    -1, 115, -1, 101, 70, -1, 39, 114, -5, -3,
    -1, 100, 85, 7, 23, -23, -13, -5, -1, 113,
    -1, 112, 54, -3, -1, 99, 69, -1, 84, 38,
    -3, -1, 98, 22, -1, 97, -1, 6, 96, -9,
    -5, -1, 83, -1, 53, 68, -1, 37, 82, -1,
    81, -1, 21, 5, -33, -23, -13, -7, -3, -1,
    52, 67, -1, 80, 36, -3, -1, 66, 51, 20,
    -5, -1, 65, -1, 4, 64, -1, 35, 50, -3,
    -1, 19, 49, -3, -1, 3, 48, 34, -3, -1,
    18, 33, -1, 2, 32, -3, -1, 17, 1, 16,
    0
};
static const short kL3Tab18[511] = {
    -509, -503, -461, -323, -103, -37, -27, -15, -7, -3,
    -1, 239, 254, -1, 223, 253, -3, -1, 207, 252,
    -1, 191, 251, -5, -1, 175, -1, 250, 159, -3,
    -1, 249, 248, 143, -7, -3, -1, 127, 247, -1,
    111, 246, 255, -9, -5, -3, -1, 95, 245, 79,
    -1, 244, 243, -53, -1, 240, -1, 63, -29, -19,
    -13, -7, -5, -1, 206, -1, 236, 221, 222, -1,
    233, -1, 234, 217, -1, 238, -1, 237, 235, -3,
    -1, 190, 205, -3, -1, 220, 219, 174, -11, -5,
    -1, 204, -1, 173, 218, -3, -1, 126, 172, 202,
    -5, -3, -1, 201, 125, 94, 189, 242, -93, -5,
    -3, -1, 47, 15, 31, -1, 241, -49, -25, -13,
    -5, -1, 158, -1, 188, 203, -3, -1, 142, 232,
    -1, 157, 231, -7, -3, -1, 187, 141, -1, 216,
    110, -1, 230, 156, -13, -7, -3, -1, 171, 186,
    -1, 229, 215, -1, 78, -1, 228, 140, -3, -1,
    200, 62, -1, 109, -1, 214, 155, -19, -11, -5,
    -3, -1, 185, 170, 225, -1, 212, -1, 184, 169,
    -5, -1, 123, -1, 183, 208, 227, -7, -3, -1,
    14, 224, -1, 93, 213, -3, -1, 124, 199, -1,
    77, 139, -75, -45, -27, -13, -7, -3, -1, 154,
    108, -1, 198, 61, -3, -1, 92, 197, 13, -7,
    -3, -1, 138, 168, -1, 153, 76, -3, -1, 182,
    122, 60, -11, -5, -3, -1, 91, 137, 28, -1,
    192, -1, 152, 121, -1, 226, -1, 46, 30, -15,
    -7, -3, -1, 211, 45, -1, 210, 209, -5, -1,
    59, -1, 151, 136, 29, -7, -3, -1, 196, 107,
    -1, 195, 167, -1, 44, -1, 194, 181, -23, -13,
    -7, -3, -1, 193, 12, -1, 75, 180, -3, -1,
    106, 166, 179, -5, -3, -1, 90, 165, 43, -1,
    178, 27, -13, -5, -1, 177, -1, 11, 176, -3,
    -1, 105, 150, -1, 74, 164, -5, -3, -1, 120,
    135, 163, -3, -1, 58, 89, 42, -97, -57, -33,
    -19, -11, -5, -3, -1, 149, 104, 161, -3, -1,
    134, 119, 148, -5, -3, -1, 73, 87, 103, 162,
    -5, -1, 26, -1, 10, 160, -3, -1, 57, 147,
    -1, 88, 133, -9, -3, -1, 41, 146, -3, -1,
    118, 9, 25, -5, -1, 145, -1, 144, 72, -3,
    -1, 132, 117, -1, 56, 131, -21, -11, -5, -3,
    -1, 102, 40, 130, -3, -1, 71, 116, 24, -3,
    -1, 129, 128, -3, -1, 8, 86, 55, -9, -5,
    -1, 115, -1, 101, 70, -1, 39, 114, -5, -3,
    -1, 100, 85, 7, 23, -23, -13, -5, -1, 113,
    -1, 112, 54, -3, -1, 99, 69, -1, 84, 38,
    -3, -1, 98, 22, -1, 97, -1, 6, 96, -9,
    -5, -1, 83, -1, 53, 68, -1, 37, 82, -1,
    81, -1, 21, 5, -33, -23, -13, -7, -3, -1,
    52, 67, -1, 80, 36, -3, -1, 66, 51, 20,
    -5, -1, 65, -1, 4, 64, -1, 35, 50, -3,
    -1, 19, 49, -3, -1, 3, 48, 34, -3, -1,
    18, 33, -1, 2, 32, -3, -1, 17, 1, 16,
    0
};
static const short kL3Tab19[511] = {
    -509, -503, -461, -323, -103, -37, -27, -15, -7, -3,
    -1, 239, 254, -1, 223, 253, -3, -1, 207, 252,
    -1, 191, 251, -5, -1, 175, -1, 250, 159, -3,
    -1, 249, 248, 143, -7, -3, -1, 127, 247, -1,
    111, 246, 255, -9, -5, -3, -1, 95, 245, 79,
    -1, 244, 243, -53, -1, 240, -1, 63, -29, -19,
    -13, -7, -5, -1, 206, -1, 236, 221, 222, -1,
    233, -1, 234, 217, -1, 238, -1, 237, 235, -3,
    -1, 190, 205, -3, -1, 220, 219, 174, -11, -5,
    -1, 204, -1, 173, 218, -3, -1, 126, 172, 202,
    -5, -3, -1, 201, 125, 94, 189, 242, -93, -5,
    -3, -1, 47, 15, 31, -1, 241, -49, -25, -13,
    -5, -1, 158, -1, 188, 203, -3, -1, 142, 232,
    -1, 157, 231, -7, -3, -1, 187, 141, -1, 216,
    110, -1, 230, 156, -13, -7, -3, -1, 171, 186,
    -1, 229, 215, -1, 78, -1, 228, 140, -3, -1,
    200, 62, -1, 109, -1, 214, 155, -19, -11, -5,
    -3, -1, 185, 170, 225, -1, 212, -1, 184, 169,
    -5, -1, 123, -1, 183, 208, 227, -7, -3, -1,
    14, 224, -1, 93, 213, -3, -1, 124, 199, -1,
    77, 139, -75, -45, -27, -13, -7, -3, -1, 154,
    108, -1, 198, 61, -3, -1, 92, 197, 13, -7,
    -3, -1, 138, 168, -1, 153, 76, -3, -1, 182,
    122, 60, -11, -5, -3, -1, 91, 137, 28, -1,
    192, -1, 152, 121, -1, 226, -1, 46, 30, -15,
    -7, -3, -1, 211, 45, -1, 210, 209, -5, -1,
    59, -1, 151, 136, 29, -7, -3, -1, 196, 107,
    -1, 195, 167, -1, 44, -1, 194, 181, -23, -13,
    -7, -3, -1, 193, 12, -1, 75, 180, -3, -1,
    106, 166, 179, -5, -3, -1, 90, 165, 43, -1,
    178, 27, -13, -5, -1, 177, -1, 11, 176, -3,
    -1, 105, 150, -1, 74, 164, -5, -3, -1, 120,
    135, 163, -3, -1, 58, 89, 42, -97, -57, -33,
    -19, -11, -5, -3, -1, 149, 104, 161, -3, -1,
    134, 119, 148, -5, -3, -1, 73, 87, 103, 162,
    -5, -1, 26, -1, 10, 160, -3, -1, 57, 147,
    -1, 88, 133, -9, -3, -1, 41, 146, -3, -1,
    118, 9, 25, -5, -1, 145, -1, 144, 72, -3,
    -1, 132, 117, -1, 56, 131, -21, -11, -5, -3,
    -1, 102, 40, 130, -3, -1, 71, 116, 24, -3,
    -1, 129, 128, -3, -1, 8, 86, 55, -9, -5,
    -1, 115, -1, 101, 70, -1, 39, 114, -5, -3,
    -1, 100, 85, 7, 23, -23, -13, -5, -1, 113,
    -1, 112, 54, -3, -1, 99, 69, -1, 84, 38,
    -3, -1, 98, 22, -1, 97, -1, 6, 96, -9,
    -5, -1, 83, -1, 53, 68, -1, 37, 82, -1,
    81, -1, 21, 5, -33, -23, -13, -7, -3, -1,
    52, 67, -1, 80, 36, -3, -1, 66, 51, 20,
    -5, -1, 65, -1, 4, 64, -1, 35, 50, -3,
    -1, 19, 49, -3, -1, 3, 48, 34, -3, -1,
    18, 33, -1, 2, 32, -3, -1, 17, 1, 16,
    0
};
static const short kL3Tab20[511] = {
    -509, -503, -461, -323, -103, -37, -27, -15, -7, -3,
    -1, 239, 254, -1, 223, 253, -3, -1, 207, 252,
    -1, 191, 251, -5, -1, 175, -1, 250, 159, -3,
    -1, 249, 248, 143, -7, -3, -1, 127, 247, -1,
    111, 246, 255, -9, -5, -3, -1, 95, 245, 79,
    -1, 244, 243, -53, -1, 240, -1, 63, -29, -19,
    -13, -7, -5, -1, 206, -1, 236, 221, 222, -1,
    233, -1, 234, 217, -1, 238, -1, 237, 235, -3,
    -1, 190, 205, -3, -1, 220, 219, 174, -11, -5,
    -1, 204, -1, 173, 218, -3, -1, 126, 172, 202,
    -5, -3, -1, 201, 125, 94, 189, 242, -93, -5,
    -3, -1, 47, 15, 31, -1, 241, -49, -25, -13,
    -5, -1, 158, -1, 188, 203, -3, -1, 142, 232,
    -1, 157, 231, -7, -3, -1, 187, 141, -1, 216,
    110, -1, 230, 156, -13, -7, -3, -1, 171, 186,
    -1, 229, 215, -1, 78, -1, 228, 140, -3, -1,
    200, 62, -1, 109, -1, 214, 155, -19, -11, -5,
    -3, -1, 185, 170, 225, -1, 212, -1, 184, 169,
    -5, -1, 123, -1, 183, 208, 227, -7, -3, -1,
    14, 224, -1, 93, 213, -3, -1, 124, 199, -1,
    77, 139, -75, -45, -27, -13, -7, -3, -1, 154,
    108, -1, 198, 61, -3, -1, 92, 197, 13, -7,
    -3, -1, 138, 168, -1, 153, 76, -3, -1, 182,
    122, 60, -11, -5, -3, -1, 91, 137, 28, -1,
    192, -1, 152, 121, -1, 226, -1, 46, 30, -15,
    -7, -3, -1, 211, 45, -1, 210, 209, -5, -1,
    59, -1, 151, 136, 29, -7, -3, -1, 196, 107,
    -1, 195, 167, -1, 44, -1, 194, 181, -23, -13,
    -7, -3, -1, 193, 12, -1, 75, 180, -3, -1,
    106, 166, 179, -5, -3, -1, 90, 165, 43, -1,
    178, 27, -13, -5, -1, 177, -1, 11, 176, -3,
    -1, 105, 150, -1, 74, 164, -5, -3, -1, 120,
    135, 163, -3, -1, 58, 89, 42, -97, -57, -33,
    -19, -11, -5, -3, -1, 149, 104, 161, -3, -1,
    134, 119, 148, -5, -3, -1, 73, 87, 103, 162,
    -5, -1, 26, -1, 10, 160, -3, -1, 57, 147,
    -1, 88, 133, -9, -3, -1, 41, 146, -3, -1,
    118, 9, 25, -5, -1, 145, -1, 144, 72, -3,
    -1, 132, 117, -1, 56, 131, -21, -11, -5, -3,
    -1, 102, 40, 130, -3, -1, 71, 116, 24, -3,
    -1, 129, 128, -3, -1, 8, 86, 55, -9, -5,
    -1, 115, -1, 101, 70, -1, 39, 114, -5, -3,
    -1, 100, 85, 7, 23, -23, -13, -5, -1, 113,
    -1, 112, 54, -3, -1, 99, 69, -1, 84, 38,
    -3, -1, 98, 22, -1, 97, -1, 6, 96, -9,
    -5, -1, 83, -1, 53, 68, -1, 37, 82, -1,
    81, -1, 21, 5, -33, -23, -13, -7, -3, -1,
    52, 67, -1, 80, 36, -3, -1, 66, 51, 20,
    -5, -1, 65, -1, 4, 64, -1, 35, 50, -3,
    -1, 19, 49, -3, -1, 3, 48, 34, -3, -1,
    18, 33, -1, 2, 32, -3, -1, 17, 1, 16,
    0
};
static const short kL3Tab21[511] = {
    -509, -503, -461, -323, -103, -37, -27, -15, -7, -3,
    -1, 239, 254, -1, 223, 253, -3, -1, 207, 252,
    -1, 191, 251, -5, -1, 175, -1, 250, 159, -3,
    -1, 249, 248, 143, -7, -3, -1, 127, 247, -1,
    111, 246, 255, -9, -5, -3, -1, 95, 245, 79,
    -1, 244, 243, -53, -1, 240, -1, 63, -29, -19,
    -13, -7, -5, -1, 206, -1, 236, 221, 222, -1,
    233, -1, 234, 217, -1, 238, -1, 237, 235, -3,
    -1, 190, 205, -3, -1, 220, 219, 174, -11, -5,
    -1, 204, -1, 173, 218, -3, -1, 126, 172, 202,
    -5, -3, -1, 201, 125, 94, 189, 242, -93, -5,
    -3, -1, 47, 15, 31, -1, 241, -49, -25, -13,
    -5, -1, 158, -1, 188, 203, -3, -1, 142, 232,
    -1, 157, 231, -7, -3, -1, 187, 141, -1, 216,
    110, -1, 230, 156, -13, -7, -3, -1, 171, 186,
    -1, 229, 215, -1, 78, -1, 228, 140, -3, -1,
    200, 62, -1, 109, -1, 214, 155, -19, -11, -5,
    -3, -1, 185, 170, 225, -1, 212, -1, 184, 169,
    -5, -1, 123, -1, 183, 208, 227, -7, -3, -1,
    14, 224, -1, 93, 213, -3, -1, 124, 199, -1,
    77, 139, -75, -45, -27, -13, -7, -3, -1, 154,
    108, -1, 198, 61, -3, -1, 92, 197, 13, -7,
    -3, -1, 138, 168, -1, 153, 76, -3, -1, 182,
    122, 60, -11, -5, -3, -1, 91, 137, 28, -1,
    192, -1, 152, 121, -1, 226, -1, 46, 30, -15,
    -7, -3, -1, 211, 45, -1, 210, 209, -5, -1,
    59, -1, 151, 136, 29, -7, -3, -1, 196, 107,
    -1, 195, 167, -1, 44, -1, 194, 181, -23, -13,
    -7, -3, -1, 193, 12, -1, 75, 180, -3, -1,
    106, 166, 179, -5, -3, -1, 90, 165, 43, -1,
    178, 27, -13, -5, -1, 177, -1, 11, 176, -3,
    -1, 105, 150, -1, 74, 164, -5, -3, -1, 120,
    135, 163, -3, -1, 58, 89, 42, -97, -57, -33,
    -19, -11, -5, -3, -1, 149, 104, 161, -3, -1,
    134, 119, 148, -5, -3, -1, 73, 87, 103, 162,
    -5, -1, 26, -1, 10, 160, -3, -1, 57, 147,
    -1, 88, 133, -9, -3, -1, 41, 146, -3, -1,
    118, 9, 25, -5, -1, 145, -1, 144, 72, -3,
    -1, 132, 117, -1, 56, 131, -21, -11, -5, -3,
    -1, 102, 40, 130, -3, -1, 71, 116, 24, -3,
    -1, 129, 128, -3, -1, 8, 86, 55, -9, -5,
    -1, 115, -1, 101, 70, -1, 39, 114, -5, -3,
    -1, 100, 85, 7, 23, -23, -13, -5, -1, 113,
    -1, 112, 54, -3, -1, 99, 69, -1, 84, 38,
    -3, -1, 98, 22, -1, 97, -1, 6, 96, -9,
    -5, -1, 83, -1, 53, 68, -1, 37, 82, -1,
    81, -1, 21, 5, -33, -23, -13, -7, -3, -1,
    52, 67, -1, 80, 36, -3, -1, 66, 51, 20,
    -5, -1, 65, -1, 4, 64, -1, 35, 50, -3,
    -1, 19, 49, -3, -1, 3, 48, 34, -3, -1,
    18, 33, -1, 2, 32, -3, -1, 17, 1, 16,
    0
};
static const short kL3Tab22[511] = {
    -509, -503, -461, -323, -103, -37, -27, -15, -7, -3,
    -1, 239, 254, -1, 223, 253, -3, -1, 207, 252,
    -1, 191, 251, -5, -1, 175, -1, 250, 159, -3,
    -1, 249, 248, 143, -7, -3, -1, 127, 247, -1,
    111, 246, 255, -9, -5, -3, -1, 95, 245, 79,
    -1, 244, 243, -53, -1, 240, -1, 63, -29, -19,
    -13, -7, -5, -1, 206, -1, 236, 221, 222, -1,
    233, -1, 234, 217, -1, 238, -1, 237, 235, -3,
    -1, 190, 205, -3, -1, 220, 219, 174, -11, -5,
    -1, 204, -1, 173, 218, -3, -1, 126, 172, 202,
    -5, -3, -1, 201, 125, 94, 189, 242, -93, -5,
    -3, -1, 47, 15, 31, -1, 241, -49, -25, -13,
    -5, -1, 158, -1, 188, 203, -3, -1, 142, 232,
    -1, 157, 231, -7, -3, -1, 187, 141, -1, 216,
    110, -1, 230, 156, -13, -7, -3, -1, 171, 186,
    -1, 229, 215, -1, 78, -1, 228, 140, -3, -1,
    200, 62, -1, 109, -1, 214, 155, -19, -11, -5,
    -3, -1, 185, 170, 225, -1, 212, -1, 184, 169,
    -5, -1, 123, -1, 183, 208, 227, -7, -3, -1,
    14, 224, -1, 93, 213, -3, -1, 124, 199, -1,
    77, 139, -75, -45, -27, -13, -7, -3, -1, 154,
    108, -1, 198, 61, -3, -1, 92, 197, 13, -7,
    -3, -1, 138, 168, -1, 153, 76, -3, -1, 182,
    122, 60, -11, -5, -3, -1, 91, 137, 28, -1,
    192, -1, 152, 121, -1, 226, -1, 46, 30, -15,
    -7, -3, -1, 211, 45, -1, 210, 209, -5, -1,
    59, -1, 151, 136, 29, -7, -3, -1, 196, 107,
    -1, 195, 167, -1, 44, -1, 194, 181, -23, -13,
    -7, -3, -1, 193, 12, -1, 75, 180, -3, -1,
    106, 166, 179, -5, -3, -1, 90, 165, 43, -1,
    178, 27, -13, -5, -1, 177, -1, 11, 176, -3,
    -1, 105, 150, -1, 74, 164, -5, -3, -1, 120,
    135, 163, -3, -1, 58, 89, 42, -97, -57, -33,
    -19, -11, -5, -3, -1, 149, 104, 161, -3, -1,
    134, 119, 148, -5, -3, -1, 73, 87, 103, 162,
    -5, -1, 26, -1, 10, 160, -3, -1, 57, 147,
    -1, 88, 133, -9, -3, -1, 41, 146, -3, -1,
    118, 9, 25, -5, -1, 145, -1, 144, 72, -3,
    -1, 132, 117, -1, 56, 131, -21, -11, -5, -3,
    -1, 102, 40, 130, -3, -1, 71, 116, 24, -3,
    -1, 129, 128, -3, -1, 8, 86, 55, -9, -5,
    -1, 115, -1, 101, 70, -1, 39, 114, -5, -3,
    -1, 100, 85, 7, 23, -23, -13, -5, -1, 113,
    -1, 112, 54, -3, -1, 99, 69, -1, 84, 38,
    -3, -1, 98, 22, -1, 97, -1, 6, 96, -9,
    -5, -1, 83, -1, 53, 68, -1, 37, 82, -1,
    81, -1, 21, 5, -33, -23, -13, -7, -3, -1,
    52, 67, -1, 80, 36, -3, -1, 66, 51, 20,
    -5, -1, 65, -1, 4, 64, -1, 35, 50, -3,
    -1, 19, 49, -3, -1, 3, 48, 34, -3, -1,
    18, 33, -1, 2, 32, -3, -1, 17, 1, 16,
    0
};
static const short kL3Tab23[511] = {
    -509, -503, -461, -323, -103, -37, -27, -15, -7, -3,
    -1, 239, 254, -1, 223, 253, -3, -1, 207, 252,
    -1, 191, 251, -5, -1, 175, -1, 250, 159, -3,
    -1, 249, 248, 143, -7, -3, -1, 127, 247, -1,
    111, 246, 255, -9, -5, -3, -1, 95, 245, 79,
    -1, 244, 243, -53, -1, 240, -1, 63, -29, -19,
    -13, -7, -5, -1, 206, -1, 236, 221, 222, -1,
    233, -1, 234, 217, -1, 238, -1, 237, 235, -3,
    -1, 190, 205, -3, -1, 220, 219, 174, -11, -5,
    -1, 204, -1, 173, 218, -3, -1, 126, 172, 202,
    -5, -3, -1, 201, 125, 94, 189, 242, -93, -5,
    -3, -1, 47, 15, 31, -1, 241, -49, -25, -13,
    -5, -1, 158, -1, 188, 203, -3, -1, 142, 232,
    -1, 157, 231, -7, -3, -1, 187, 141, -1, 216,
    110, -1, 230, 156, -13, -7, -3, -1, 171, 186,
    -1, 229, 215, -1, 78, -1, 228, 140, -3, -1,
    200, 62, -1, 109, -1, 214, 155, -19, -11, -5,
    -3, -1, 185, 170, 225, -1, 212, -1, 184, 169,
    -5, -1, 123, -1, 183, 208, 227, -7, -3, -1,
    14, 224, -1, 93, 213, -3, -1, 124, 199, -1,
    77, 139, -75, -45, -27, -13, -7, -3, -1, 154,
    108, -1, 198, 61, -3, -1, 92, 197, 13, -7,
    -3, -1, 138, 168, -1, 153, 76, -3, -1, 182,
    122, 60, -11, -5, -3, -1, 91, 137, 28, -1,
    192, -1, 152, 121, -1, 226, -1, 46, 30, -15,
    -7, -3, -1, 211, 45, -1, 210, 209, -5, -1,
    59, -1, 151, 136, 29, -7, -3, -1, 196, 107,
    -1, 195, 167, -1, 44, -1, 194, 181, -23, -13,
    -7, -3, -1, 193, 12, -1, 75, 180, -3, -1,
    106, 166, 179, -5, -3, -1, 90, 165, 43, -1,
    178, 27, -13, -5, -1, 177, -1, 11, 176, -3,
    -1, 105, 150, -1, 74, 164, -5, -3, -1, 120,
    135, 163, -3, -1, 58, 89, 42, -97, -57, -33,
    -19, -11, -5, -3, -1, 149, 104, 161, -3, -1,
    134, 119, 148, -5, -3, -1, 73, 87, 103, 162,
    -5, -1, 26, -1, 10, 160, -3, -1, 57, 147,
    -1, 88, 133, -9, -3, -1, 41, 146, -3, -1,
    118, 9, 25, -5, -1, 145, -1, 144, 72, -3,
    -1, 132, 117, -1, 56, 131, -21, -11, -5, -3,
    -1, 102, 40, 130, -3, -1, 71, 116, 24, -3,
    -1, 129, 128, -3, -1, 8, 86, 55, -9, -5,
    -1, 115, -1, 101, 70, -1, 39, 114, -5, -3,
    -1, 100, 85, 7, 23, -23, -13, -5, -1, 113,
    -1, 112, 54, -3, -1, 99, 69, -1, 84, 38,
    -3, -1, 98, 22, -1, 97, -1, 6, 96, -9,
    -5, -1, 83, -1, 53, 68, -1, 37, 82, -1,
    81, -1, 21, 5, -33, -23, -13, -7, -3, -1,
    52, 67, -1, 80, 36, -3, -1, 66, 51, 20,
    -5, -1, 65, -1, 4, 64, -1, 35, 50, -3,
    -1, 19, 49, -3, -1, 3, 48, 34, -3, -1,
    18, 33, -1, 2, 32, -3, -1, 17, 1, 16,
    0
};
static const short kL3Tab24[511] = {
    -451, -117, -43, -25, -15, -7, -3, -1, 239, 254,
    -1, 223, 253, -3, -1, 207, 252, -1, 191, 251,
    -5, -1, 250, -1, 175, 159, -1, 249, 248, -9,
    -5, -3, -1, 143, 127, 247, -1, 111, 246, -3,
    -1, 95, 245, -1, 79, 244, -71, -7, -3, -1,
    63, 243, -1, 47, 242, -5, -1, 241, -1, 31,
    240, -25, -9, -1, 15, -3, -1, 238, 222, -1,
    237, 206, -7, -3, -1, 236, 221, -1, 190, 235,
    -3, -1, 205, 220, -1, 174, 234, -15, -7, -3,
    -1, 189, 219, -1, 204, 158, -3, -1, 233, 173,
    -1, 218, 188, -7, -3, -1, 203, 142, -1, 232,
    157, -3, -1, 217, 126, -1, 231, 172, 255, -235,
    -143, -77, -45, -25, -15, -7, -3, -1, 202, 187,
    -1, 141, 216, -5, -3, -1, 14, 224, 13, 230,
    -5, -3, -1, 110, 156, 201, -1, 94, 186, -9,
    -5, -1, 229, -1, 171, 125, -1, 215, 228, -3,
    -1, 140, 200, -3, -1, 78, 46, 62, -15, -7,
    -3, -1, 109, 214, -1, 227, 155, -3, -1, 185,
    170, -1, 226, 30, -7, -3, -1, 225, 93, -1,
    213, 124, -3, -1, 199, 77, -1, 139, 184, -31,
    -15, -7, -3, -1, 212, 154, -1, 169, 108, -3,
    -1, 198, 61, -1, 211, 45, -7, -3, -1, 210,
    29, -1, 123, 183, -3, -1, 209, 92, -1, 197,
    138, -17, -7, -3, -1, 168, 153, -1, 76, 196,
    -3, -1, 107, 182, -3, -1, 208, 12, 60, -7,
    -3, -1, 195, 122, -1, 167, 44, -3, -1, 194,
    91, -1, 181, 28, -57, -35, -19, -7, -3, -1,
    137, 152, -1, 193, 75, -5, -3, -1, 192, 11,
    59, -3, -1, 176, 10, 26, -5, -1, 180, -1,
    106, 166, -3, -1, 121, 151, -3, -1, 160, 9,
    144, -9, -3, -1, 179, 136, -3, -1, 43, 90,
    178, -7, -3, -1, 165, 27, -1, 177, 105, -1,
    150, 164, -17, -9, -5, -3, -1, 74, 120, 135,
    -1, 58, 163, -3, -1, 89, 149, -1, 42, 162,
    -7, -3, -1, 161, 104, -1, 134, 119, -3, -1,
    73, 148, -1, 57, 147, -63, -31, -15, -7, -3,
    -1, 88, 133, -1, 41, 103, -3, -1, 118, 146,
    -1, 25, 145, -7, -3, -1, 72, 132, -1, 87,
    117, -3, -1, 56, 131, -1, 102, 40, -17, -7,
    -3, -1, 130, 24, -1, 71, 116, -5, -1, 129,
    -1, 8, 128, -1, 86, 101, -7, -5, -1, 23,
    -1, 7, 112, 115, -3, -1, 55, 39, 114, -15,
    -7, -3, -1, 70, 100, -1, 85, 113, -3, -1,
    54, 99, -1, 69, 84, -7, -3, -1, 38, 98,
    -1, 22, 97, -5, -3, -1, 6, 96, 53, -1,
    83, 68, -51, -37, -23, -15, -9, -3, -1, 37,
    82, -1, 21, -1, 5, 80, -1, 81, -1, 52,
    67, -3, -1, 36, 66, -1, 51, 20, -9, -5,
    -1, 65, -1, 4, 64, -1, 35, 50, -1, 19,
    49, -7, -5, -3, -1, 3, 48, 34, 18, -1,
    33, -1, 2, 32, -3, -1, 17, 1, -1, 16,
    0
};
static const short kL3Tab25[511] = {
    -451, -117, -43, -25, -15, -7, -3, -1, 239, 254,
    -1, 223, 253, -3, -1, 207, 252, -1, 191, 251,
    -5, -1, 250, -1, 175, 159, -1, 249, 248, -9,
    -5, -3, -1, 143, 127, 247, -1, 111, 246, -3,
    -1, 95, 245, -1, 79, 244, -71, -7, -3, -1,
    63, 243, -1, 47, 242, -5, -1, 241, -1, 31,
    240, -25, -9, -1, 15, -3, -1, 238, 222, -1,
    237, 206, -7, -3, -1, 236, 221, -1, 190, 235,
    -3, -1, 205, 220, -1, 174, 234, -15, -7, -3,
    -1, 189, 219, -1, 204, 158, -3, -1, 233, 173,
    -1, 218, 188, -7, -3, -1, 203, 142, -1, 232,
    157, -3, -1, 217, 126, -1, 231, 172, 255, -235,
    -143, -77, -45, -25, -15, -7, -3, -1, 202, 187,
    -1, 141, 216, -5, -3, -1, 14, 224, 13, 230,
    -5, -3, -1, 110, 156, 201, -1, 94, 186, -9,
    -5, -1, 229, -1, 171, 125, -1, 215, 228, -3,
    -1, 140, 200, -3, -1, 78, 46, 62, -15, -7,
    -3, -1, 109, 214, -1, 227, 155, -3, -1, 185,
    170, -1, 226, 30, -7, -3, -1, 225, 93, -1,
    213, 124, -3, -1, 199, 77, -1, 139, 184, -31,
    -15, -7, -3, -1, 212, 154, -1, 169, 108, -3,
    -1, 198, 61, -1, 211, 45, -7, -3, -1, 210,
    29, -1, 123, 183, -3, -1, 209, 92, -1, 197,
    138, -17, -7, -3, -1, 168, 153, -1, 76, 196,
    -3, -1, 107, 182, -3, -1, 208, 12, 60, -7,
    -3, -1, 195, 122, -1, 167, 44, -3, -1, 194,
    91, -1, 181, 28, -57, -35, -19, -7, -3, -1,
    137, 152, -1, 193, 75, -5, -3, -1, 192, 11,
    59, -3, -1, 176, 10, 26, -5, -1, 180, -1,
    106, 166, -3, -1, 121, 151, -3, -1, 160, 9,
    144, -9, -3, -1, 179, 136, -3, -1, 43, 90,
    178, -7, -3, -1, 165, 27, -1, 177, 105, -1,
    150, 164, -17, -9, -5, -3, -1, 74, 120, 135,
    -1, 58, 163, -3, -1, 89, 149, -1, 42, 162,
    -7, -3, -1, 161, 104, -1, 134, 119, -3, -1,
    73, 148, -1, 57, 147, -63, -31, -15, -7, -3,
    -1, 88, 133, -1, 41, 103, -3, -1, 118, 146,
    -1, 25, 145, -7, -3, -1, 72, 132, -1, 87,
    117, -3, -1, 56, 131, -1, 102, 40, -17, -7,
    -3, -1, 130, 24, -1, 71, 116, -5, -1, 129,
    -1, 8, 128, -1, 86, 101, -7, -5, -1, 23,
    -1, 7, 112, 115, -3, -1, 55, 39, 114, -15,
    -7, -3, -1, 70, 100, -1, 85, 113, -3, -1,
    54, 99, -1, 69, 84, -7, -3, -1, 38, 98,
    -1, 22, 97, -5, -3, -1, 6, 96, 53, -1,
    83, 68, -51, -37, -23, -15, -9, -3, -1, 37,
    82, -1, 21, -1, 5, 80, -1, 81, -1, 52,
    67, -3, -1, 36, 66, -1, 51, 20, -9, -5,
    -1, 65, -1, 4, 64, -1, 35, 50, -1, 19,
    49, -7, -5, -3, -1, 3, 48, 34, 18, -1,
    33, -1, 2, 32, -3, -1, 17, 1, -1, 16,
    0
};
static const short kL3Tab26[511] = {
    -451, -117, -43, -25, -15, -7, -3, -1, 239, 254,
    -1, 223, 253, -3, -1, 207, 252, -1, 191, 251,
    -5, -1, 250, -1, 175, 159, -1, 249, 248, -9,
    -5, -3, -1, 143, 127, 247, -1, 111, 246, -3,
    -1, 95, 245, -1, 79, 244, -71, -7, -3, -1,
    63, 243, -1, 47, 242, -5, -1, 241, -1, 31,
    240, -25, -9, -1, 15, -3, -1, 238, 222, -1,
    237, 206, -7, -3, -1, 236, 221, -1, 190, 235,
    -3, -1, 205, 220, -1, 174, 234, -15, -7, -3,
    -1, 189, 219, -1, 204, 158, -3, -1, 233, 173,
    -1, 218, 188, -7, -3, -1, 203, 142, -1, 232,
    157, -3, -1, 217, 126, -1, 231, 172, 255, -235,
    -143, -77, -45, -25, -15, -7, -3, -1, 202, 187,
    -1, 141, 216, -5, -3, -1, 14, 224, 13, 230,
    -5, -3, -1, 110, 156, 201, -1, 94, 186, -9,
    -5, -1, 229, -1, 171, 125, -1, 215, 228, -3,
    -1, 140, 200, -3, -1, 78, 46, 62, -15, -7,
    -3, -1, 109, 214, -1, 227, 155, -3, -1, 185,
    170, -1, 226, 30, -7, -3, -1, 225, 93, -1,
    213, 124, -3, -1, 199, 77, -1, 139, 184, -31,
    -15, -7, -3, -1, 212, 154, -1, 169, 108, -3,
    -1, 198, 61, -1, 211, 45, -7, -3, -1, 210,
    29, -1, 123, 183, -3, -1, 209, 92, -1, 197,
    138, -17, -7, -3, -1, 168, 153, -1, 76, 196,
    -3, -1, 107, 182, -3, -1, 208, 12, 60, -7,
    -3, -1, 195, 122, -1, 167, 44, -3, -1, 194,
    91, -1, 181, 28, -57, -35, -19, -7, -3, -1,
    137, 152, -1, 193, 75, -5, -3, -1, 192, 11,
    59, -3, -1, 176, 10, 26, -5, -1, 180, -1,
    106, 166, -3, -1, 121, 151, -3, -1, 160, 9,
    144, -9, -3, -1, 179, 136, -3, -1, 43, 90,
    178, -7, -3, -1, 165, 27, -1, 177, 105, -1,
    150, 164, -17, -9, -5, -3, -1, 74, 120, 135,
    -1, 58, 163, -3, -1, 89, 149, -1, 42, 162,
    -7, -3, -1, 161, 104, -1, 134, 119, -3, -1,
    73, 148, -1, 57, 147, -63, -31, -15, -7, -3,
    -1, 88, 133, -1, 41, 103, -3, -1, 118, 146,
    -1, 25, 145, -7, -3, -1, 72, 132, -1, 87,
    117, -3, -1, 56, 131, -1, 102, 40, -17, -7,
    -3, -1, 130, 24, -1, 71, 116, -5, -1, 129,
    -1, 8, 128, -1, 86, 101, -7, -5, -1, 23,
    -1, 7, 112, 115, -3, -1, 55, 39, 114, -15,
    -7, -3, -1, 70, 100, -1, 85, 113, -3, -1,
    54, 99, -1, 69, 84, -7, -3, -1, 38, 98,
    -1, 22, 97, -5, -3, -1, 6, 96, 53, -1,
    83, 68, -51, -37, -23, -15, -9, -3, -1, 37,
    82, -1, 21, -1, 5, 80, -1, 81, -1, 52,
    67, -3, -1, 36, 66, -1, 51, 20, -9, -5,
    -1, 65, -1, 4, 64, -1, 35, 50, -1, 19,
    49, -7, -5, -3, -1, 3, 48, 34, 18, -1,
    33, -1, 2, 32, -3, -1, 17, 1, -1, 16,
    0
};
static const short kL3Tab27[511] = {
    -451, -117, -43, -25, -15, -7, -3, -1, 239, 254,
    -1, 223, 253, -3, -1, 207, 252, -1, 191, 251,
    -5, -1, 250, -1, 175, 159, -1, 249, 248, -9,
    -5, -3, -1, 143, 127, 247, -1, 111, 246, -3,
    -1, 95, 245, -1, 79, 244, -71, -7, -3, -1,
    63, 243, -1, 47, 242, -5, -1, 241, -1, 31,
    240, -25, -9, -1, 15, -3, -1, 238, 222, -1,
    237, 206, -7, -3, -1, 236, 221, -1, 190, 235,
    -3, -1, 205, 220, -1, 174, 234, -15, -7, -3,
    -1, 189, 219, -1, 204, 158, -3, -1, 233, 173,
    -1, 218, 188, -7, -3, -1, 203, 142, -1, 232,
    157, -3, -1, 217, 126, -1, 231, 172, 255, -235,
    -143, -77, -45, -25, -15, -7, -3, -1, 202, 187,
    -1, 141, 216, -5, -3, -1, 14, 224, 13, 230,
    -5, -3, -1, 110, 156, 201, -1, 94, 186, -9,
    -5, -1, 229, -1, 171, 125, -1, 215, 228, -3,
    -1, 140, 200, -3, -1, 78, 46, 62, -15, -7,
    -3, -1, 109, 214, -1, 227, 155, -3, -1, 185,
    170, -1, 226, 30, -7, -3, -1, 225, 93, -1,
    213, 124, -3, -1, 199, 77, -1, 139, 184, -31,
    -15, -7, -3, -1, 212, 154, -1, 169, 108, -3,
    -1, 198, 61, -1, 211, 45, -7, -3, -1, 210,
    29, -1, 123, 183, -3, -1, 209, 92, -1, 197,
    138, -17, -7, -3, -1, 168, 153, -1, 76, 196,
    -3, -1, 107, 182, -3, -1, 208, 12, 60, -7,
    -3, -1, 195, 122, -1, 167, 44, -3, -1, 194,
    91, -1, 181, 28, -57, -35, -19, -7, -3, -1,
    137, 152, -1, 193, 75, -5, -3, -1, 192, 11,
    59, -3, -1, 176, 10, 26, -5, -1, 180, -1,
    106, 166, -3, -1, 121, 151, -3, -1, 160, 9,
    144, -9, -3, -1, 179, 136, -3, -1, 43, 90,
    178, -7, -3, -1, 165, 27, -1, 177, 105, -1,
    150, 164, -17, -9, -5, -3, -1, 74, 120, 135,
    -1, 58, 163, -3, -1, 89, 149, -1, 42, 162,
    -7, -3, -1, 161, 104, -1, 134, 119, -3, -1,
    73, 148, -1, 57, 147, -63, -31, -15, -7, -3,
    -1, 88, 133, -1, 41, 103, -3, -1, 118, 146,
    -1, 25, 145, -7, -3, -1, 72, 132, -1, 87,
    117, -3, -1, 56, 131, -1, 102, 40, -17, -7,
    -3, -1, 130, 24, -1, 71, 116, -5, -1, 129,
    -1, 8, 128, -1, 86, 101, -7, -5, -1, 23,
    -1, 7, 112, 115, -3, -1, 55, 39, 114, -15,
    -7, -3, -1, 70, 100, -1, 85, 113, -3, -1,
    54, 99, -1, 69, 84, -7, -3, -1, 38, 98,
    -1, 22, 97, -5, -3, -1, 6, 96, 53, -1,
    83, 68, -51, -37, -23, -15, -9, -3, -1, 37,
    82, -1, 21, -1, 5, 80, -1, 81, -1, 52,
    67, -3, -1, 36, 66, -1, 51, 20, -9, -5,
    -1, 65, -1, 4, 64, -1, 35, 50, -1, 19,
    49, -7, -5, -3, -1, 3, 48, 34, 18, -1,
    33, -1, 2, 32, -3, -1, 17, 1, -1, 16,
    0
};
static const short kL3Tab28[511] = {
    -451, -117, -43, -25, -15, -7, -3, -1, 239, 254,
    -1, 223, 253, -3, -1, 207, 252, -1, 191, 251,
    -5, -1, 250, -1, 175, 159, -1, 249, 248, -9,
    -5, -3, -1, 143, 127, 247, -1, 111, 246, -3,
    -1, 95, 245, -1, 79, 244, -71, -7, -3, -1,
    63, 243, -1, 47, 242, -5, -1, 241, -1, 31,
    240, -25, -9, -1, 15, -3, -1, 238, 222, -1,
    237, 206, -7, -3, -1, 236, 221, -1, 190, 235,
    -3, -1, 205, 220, -1, 174, 234, -15, -7, -3,
    -1, 189, 219, -1, 204, 158, -3, -1, 233, 173,
    -1, 218, 188, -7, -3, -1, 203, 142, -1, 232,
    157, -3, -1, 217, 126, -1, 231, 172, 255, -235,
    -143, -77, -45, -25, -15, -7, -3, -1, 202, 187,
    -1, 141, 216, -5, -3, -1, 14, 224, 13, 230,
    -5, -3, -1, 110, 156, 201, -1, 94, 186, -9,
    -5, -1, 229, -1, 171, 125, -1, 215, 228, -3,
    -1, 140, 200, -3, -1, 78, 46, 62, -15, -7,
    -3, -1, 109, 214, -1, 227, 155, -3, -1, 185,
    170, -1, 226, 30, -7, -3, -1, 225, 93, -1,
    213, 124, -3, -1, 199, 77, -1, 139, 184, -31,
    -15, -7, -3, -1, 212, 154, -1, 169, 108, -3,
    -1, 198, 61, -1, 211, 45, -7, -3, -1, 210,
    29, -1, 123, 183, -3, -1, 209, 92, -1, 197,
    138, -17, -7, -3, -1, 168, 153, -1, 76, 196,
    -3, -1, 107, 182, -3, -1, 208, 12, 60, -7,
    -3, -1, 195, 122, -1, 167, 44, -3, -1, 194,
    91, -1, 181, 28, -57, -35, -19, -7, -3, -1,
    137, 152, -1, 193, 75, -5, -3, -1, 192, 11,
    59, -3, -1, 176, 10, 26, -5, -1, 180, -1,
    106, 166, -3, -1, 121, 151, -3, -1, 160, 9,
    144, -9, -3, -1, 179, 136, -3, -1, 43, 90,
    178, -7, -3, -1, 165, 27, -1, 177, 105, -1,
    150, 164, -17, -9, -5, -3, -1, 74, 120, 135,
    -1, 58, 163, -3, -1, 89, 149, -1, 42, 162,
    -7, -3, -1, 161, 104, -1, 134, 119, -3, -1,
    73, 148, -1, 57, 147, -63, -31, -15, -7, -3,
    -1, 88, 133, -1, 41, 103, -3, -1, 118, 146,
    -1, 25, 145, -7, -3, -1, 72, 132, -1, 87,
    117, -3, -1, 56, 131, -1, 102, 40, -17, -7,
    -3, -1, 130, 24, -1, 71, 116, -5, -1, 129,
    -1, 8, 128, -1, 86, 101, -7, -5, -1, 23,
    -1, 7, 112, 115, -3, -1, 55, 39, 114, -15,
    -7, -3, -1, 70, 100, -1, 85, 113, -3, -1,
    54, 99, -1, 69, 84, -7, -3, -1, 38, 98,
    -1, 22, 97, -5, -3, -1, 6, 96, 53, -1,
    83, 68, -51, -37, -23, -15, -9, -3, -1, 37,
    82, -1, 21, -1, 5, 80, -1, 81, -1, 52,
    67, -3, -1, 36, 66, -1, 51, 20, -9, -5,
    -1, 65, -1, 4, 64, -1, 35, 50, -1, 19,
    49, -7, -5, -3, -1, 3, 48, 34, 18, -1,
    33, -1, 2, 32, -3, -1, 17, 1, -1, 16,
    0
};
static const short kL3Tab29[511] = {
    -451, -117, -43, -25, -15, -7, -3, -1, 239, 254,
    -1, 223, 253, -3, -1, 207, 252, -1, 191, 251,
    -5, -1, 250, -1, 175, 159, -1, 249, 248, -9,
    -5, -3, -1, 143, 127, 247, -1, 111, 246, -3,
    -1, 95, 245, -1, 79, 244, -71, -7, -3, -1,
    63, 243, -1, 47, 242, -5, -1, 241, -1, 31,
    240, -25, -9, -1, 15, -3, -1, 238, 222, -1,
    237, 206, -7, -3, -1, 236, 221, -1, 190, 235,
    -3, -1, 205, 220, -1, 174, 234, -15, -7, -3,
    -1, 189, 219, -1, 204, 158, -3, -1, 233, 173,
    -1, 218, 188, -7, -3, -1, 203, 142, -1, 232,
    157, -3, -1, 217, 126, -1, 231, 172, 255, -235,
    -143, -77, -45, -25, -15, -7, -3, -1, 202, 187,
    -1, 141, 216, -5, -3, -1, 14, 224, 13, 230,
    -5, -3, -1, 110, 156, 201, -1, 94, 186, -9,
    -5, -1, 229, -1, 171, 125, -1, 215, 228, -3,
    -1, 140, 200, -3, -1, 78, 46, 62, -15, -7,
    -3, -1, 109, 214, -1, 227, 155, -3, -1, 185,
    170, -1, 226, 30, -7, -3, -1, 225, 93, -1,
    213, 124, -3, -1, 199, 77, -1, 139, 184, -31,
    -15, -7, -3, -1, 212, 154, -1, 169, 108, -3,
    -1, 198, 61, -1, 211, 45, -7, -3, -1, 210,
    29, -1, 123, 183, -3, -1, 209, 92, -1, 197,
    138, -17, -7, -3, -1, 168, 153, -1, 76, 196,
    -3, -1, 107, 182, -3, -1, 208, 12, 60, -7,
    -3, -1, 195, 122, -1, 167, 44, -3, -1, 194,
    91, -1, 181, 28, -57, -35, -19, -7, -3, -1,
    137, 152, -1, 193, 75, -5, -3, -1, 192, 11,
    59, -3, -1, 176, 10, 26, -5, -1, 180, -1,
    106, 166, -3, -1, 121, 151, -3, -1, 160, 9,
    144, -9, -3, -1, 179, 136, -3, -1, 43, 90,
    178, -7, -3, -1, 165, 27, -1, 177, 105, -1,
    150, 164, -17, -9, -5, -3, -1, 74, 120, 135,
    -1, 58, 163, -3, -1, 89, 149, -1, 42, 162,
    -7, -3, -1, 161, 104, -1, 134, 119, -3, -1,
    73, 148, -1, 57, 147, -63, -31, -15, -7, -3,
    -1, 88, 133, -1, 41, 103, -3, -1, 118, 146,
    -1, 25, 145, -7, -3, -1, 72, 132, -1, 87,
    117, -3, -1, 56, 131, -1, 102, 40, -17, -7,
    -3, -1, 130, 24, -1, 71, 116, -5, -1, 129,
    -1, 8, 128, -1, 86, 101, -7, -5, -1, 23,
    -1, 7, 112, 115, -3, -1, 55, 39, 114, -15,
    -7, -3, -1, 70, 100, -1, 85, 113, -3, -1,
    54, 99, -1, 69, 84, -7, -3, -1, 38, 98,
    -1, 22, 97, -5, -3, -1, 6, 96, 53, -1,
    83, 68, -51, -37, -23, -15, -9, -3, -1, 37,
    82, -1, 21, -1, 5, 80, -1, 81, -1, 52,
    67, -3, -1, 36, 66, -1, 51, 20, -9, -5,
    -1, 65, -1, 4, 64, -1, 35, 50, -1, 19,
    49, -7, -5, -3, -1, 3, 48, 34, 18, -1,
    33, -1, 2, 32, -3, -1, 17, 1, -1, 16,
    0
};
static const short kL3Tab30[511] = {
    -451, -117, -43, -25, -15, -7, -3, -1, 239, 254,
    -1, 223, 253, -3, -1, 207, 252, -1, 191, 251,
    -5, -1, 250, -1, 175, 159, -1, 249, 248, -9,
    -5, -3, -1, 143, 127, 247, -1, 111, 246, -3,
    -1, 95, 245, -1, 79, 244, -71, -7, -3, -1,
    63, 243, -1, 47, 242, -5, -1, 241, -1, 31,
    240, -25, -9, -1, 15, -3, -1, 238, 222, -1,
    237, 206, -7, -3, -1, 236, 221, -1, 190, 235,
    -3, -1, 205, 220, -1, 174, 234, -15, -7, -3,
    -1, 189, 219, -1, 204, 158, -3, -1, 233, 173,
    -1, 218, 188, -7, -3, -1, 203, 142, -1, 232,
    157, -3, -1, 217, 126, -1, 231, 172, 255, -235,
    -143, -77, -45, -25, -15, -7, -3, -1, 202, 187,
    -1, 141, 216, -5, -3, -1, 14, 224, 13, 230,
    -5, -3, -1, 110, 156, 201, -1, 94, 186, -9,
    -5, -1, 229, -1, 171, 125, -1, 215, 228, -3,
    -1, 140, 200, -3, -1, 78, 46, 62, -15, -7,
    -3, -1, 109, 214, -1, 227, 155, -3, -1, 185,
    170, -1, 226, 30, -7, -3, -1, 225, 93, -1,
    213, 124, -3, -1, 199, 77, -1, 139, 184, -31,
    -15, -7, -3, -1, 212, 154, -1, 169, 108, -3,
    -1, 198, 61, -1, 211, 45, -7, -3, -1, 210,
    29, -1, 123, 183, -3, -1, 209, 92, -1, 197,
    138, -17, -7, -3, -1, 168, 153, -1, 76, 196,
    -3, -1, 107, 182, -3, -1, 208, 12, 60, -7,
    -3, -1, 195, 122, -1, 167, 44, -3, -1, 194,
    91, -1, 181, 28, -57, -35, -19, -7, -3, -1,
    137, 152, -1, 193, 75, -5, -3, -1, 192, 11,
    59, -3, -1, 176, 10, 26, -5, -1, 180, -1,
    106, 166, -3, -1, 121, 151, -3, -1, 160, 9,
    144, -9, -3, -1, 179, 136, -3, -1, 43, 90,
    178, -7, -3, -1, 165, 27, -1, 177, 105, -1,
    150, 164, -17, -9, -5, -3, -1, 74, 120, 135,
    -1, 58, 163, -3, -1, 89, 149, -1, 42, 162,
    -7, -3, -1, 161, 104, -1, 134, 119, -3, -1,
    73, 148, -1, 57, 147, -63, -31, -15, -7, -3,
    -1, 88, 133, -1, 41, 103, -3, -1, 118, 146,
    -1, 25, 145, -7, -3, -1, 72, 132, -1, 87,
    117, -3, -1, 56, 131, -1, 102, 40, -17, -7,
    -3, -1, 130, 24, -1, 71, 116, -5, -1, 129,
    -1, 8, 128, -1, 86, 101, -7, -5, -1, 23,
    -1, 7, 112, 115, -3, -1, 55, 39, 114, -15,
    -7, -3, -1, 70, 100, -1, 85, 113, -3, -1,
    54, 99, -1, 69, 84, -7, -3, -1, 38, 98,
    -1, 22, 97, -5, -3, -1, 6, 96, 53, -1,
    83, 68, -51, -37, -23, -15, -9, -3, -1, 37,
    82, -1, 21, -1, 5, 80, -1, 81, -1, 52,
    67, -3, -1, 36, 66, -1, 51, 20, -9, -5,
    -1, 65, -1, 4, 64, -1, 35, 50, -1, 19,
    49, -7, -5, -3, -1, 3, 48, 34, 18, -1,
    33, -1, 2, 32, -3, -1, 17, 1, -1, 16,
    0
};
static const short kL3Tab31[511] = {
    -451, -117, -43, -25, -15, -7, -3, -1, 239, 254,
    -1, 223, 253, -3, -1, 207, 252, -1, 191, 251,
    -5, -1, 250, -1, 175, 159, -1, 249, 248, -9,
    -5, -3, -1, 143, 127, 247, -1, 111, 246, -3,
    -1, 95, 245, -1, 79, 244, -71, -7, -3, -1,
    63, 243, -1, 47, 242, -5, -1, 241, -1, 31,
    240, -25, -9, -1, 15, -3, -1, 238, 222, -1,
    237, 206, -7, -3, -1, 236, 221, -1, 190, 235,
    -3, -1, 205, 220, -1, 174, 234, -15, -7, -3,
    -1, 189, 219, -1, 204, 158, -3, -1, 233, 173,
    -1, 218, 188, -7, -3, -1, 203, 142, -1, 232,
    157, -3, -1, 217, 126, -1, 231, 172, 255, -235,
    -143, -77, -45, -25, -15, -7, -3, -1, 202, 187,
    -1, 141, 216, -5, -3, -1, 14, 224, 13, 230,
    -5, -3, -1, 110, 156, 201, -1, 94, 186, -9,
    -5, -1, 229, -1, 171, 125, -1, 215, 228, -3,
    -1, 140, 200, -3, -1, 78, 46, 62, -15, -7,
    -3, -1, 109, 214, -1, 227, 155, -3, -1, 185,
    170, -1, 226, 30, -7, -3, -1, 225, 93, -1,
    213, 124, -3, -1, 199, 77, -1, 139, 184, -31,
    -15, -7, -3, -1, 212, 154, -1, 169, 108, -3,
    -1, 198, 61, -1, 211, 45, -7, -3, -1, 210,
    29, -1, 123, 183, -3, -1, 209, 92, -1, 197,
    138, -17, -7, -3, -1, 168, 153, -1, 76, 196,
    -3, -1, 107, 182, -3, -1, 208, 12, 60, -7,
    -3, -1, 195, 122, -1, 167, 44, -3, -1, 194,
    91, -1, 181, 28, -57, -35, -19, -7, -3, -1,
    137, 152, -1, 193, 75, -5, -3, -1, 192, 11,
    59, -3, -1, 176, 10, 26, -5, -1, 180, -1,
    106, 166, -3, -1, 121, 151, -3, -1, 160, 9,
    144, -9, -3, -1, 179, 136, -3, -1, 43, 90,
    178, -7, -3, -1, 165, 27, -1, 177, 105, -1,
    150, 164, -17, -9, -5, -3, -1, 74, 120, 135,
    -1, 58, 163, -3, -1, 89, 149, -1, 42, 162,
    -7, -3, -1, 161, 104, -1, 134, 119, -3, -1,
    73, 148, -1, 57, 147, -63, -31, -15, -7, -3,
    -1, 88, 133, -1, 41, 103, -3, -1, 118, 146,
    -1, 25, 145, -7, -3, -1, 72, 132, -1, 87,
    117, -3, -1, 56, 131, -1, 102, 40, -17, -7,
    -3, -1, 130, 24, -1, 71, 116, -5, -1, 129,
    -1, 8, 128, -1, 86, 101, -7, -5, -1, 23,
    -1, 7, 112, 115, -3, -1, 55, 39, 114, -15,
    -7, -3, -1, 70, 100, -1, 85, 113, -3, -1,
    54, 99, -1, 69, 84, -7, -3, -1, 38, 98,
    -1, 22, 97, -5, -3, -1, 6, 96, 53, -1,
    83, 68, -51, -37, -23, -15, -9, -3, -1, 37,
    82, -1, 21, -1, 5, 80, -1, 81, -1, 52,
    67, -3, -1, 36, 66, -1, 51, 20, -9, -5,
    -1, 65, -1, 4, 64, -1, 35, 50, -1, 19,
    49, -7, -5, -3, -1, 3, 48, 34, 18, -1,
    33, -1, 2, 32, -3, -1, 17, 1, -1, 16,
    0
};
static const short kL3TabC0[31] = {
    -29, -21, -13, -7, -3, -1, 11, 15, -1, 13,
    14, -3, -1, 7, 5, 9, -3, -1, 6, 3,
    -1, 10, 12, -3, -1, 2, 1, -1, 4, 8,
    0
};
static const short kL3TabC1[31] = {
    -15, -7, -3, -1, 15, 14, -1, 13, 12, -3,
    -1, 11, 10, -1, 9, 8, -7, -3, -1, 7,
    6, -1, 5, 4, -3, -1, 3, 2, -1, 1,
    0
};

/// The linbits count per pair table (the extra bits a full-range code
/// value reads, sign interleaved), then the two count1 tables' trees.
static const int kL3Linbits[32] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 8, 10, 13, 4, 5, 6, 7, 8, 9, 11, 13
};

/// The scalefactor band boundaries per sampling rate (44100, 48000,
/// 32000, then the LSF rates 22050, 24000, 16000, 11025, 12000, 8000):
/// cumulative line counts for the long and short bands.
static const int kL3LongIdx[9][23] = {
    {0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 52, 62, 74, 90, 110, 134, 162, 196,
     238, 288, 342, 418, 576},
    {0, 4, 8, 12, 16, 20, 24, 30, 36, 42, 50, 60, 72, 88, 106, 128, 156, 190,
     230, 276, 330, 384, 576},
    {0, 4, 8, 12, 16, 20, 24, 30, 36, 44, 54, 66, 82, 102, 126, 156, 194,
     240, 296, 364, 448, 550, 576},
    {0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238,
     284, 336, 396, 464, 522, 576},
    {0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 114, 136, 162, 194, 232,
     278, 332, 394, 464, 540, 576},
    {0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238,
     284, 336, 396, 464, 522, 576},
    {0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238,
     284, 336, 396, 464, 522, 576},
    {0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238,
     284, 336, 396, 464, 522, 576},
    {0, 12, 24, 36, 48, 60, 72, 88, 108, 132, 160, 192, 232, 280, 336, 400,
     476, 566, 568, 570, 572, 574, 576},
};
static const int kL3ShortIdx[9][14] = {
    {0, 12, 24, 36, 48, 66, 90, 120, 156, 198, 252, 318, 408, 576},
    {0, 12, 24, 36, 48, 66, 84, 114, 150, 192, 240, 300, 378, 576},
    {0, 12, 24, 36, 48, 66, 90, 126, 174, 234, 312, 414, 540, 576},
    {0, 12, 24, 36, 54, 72, 96, 126, 168, 222, 300, 396, 522, 576},
    {0, 12, 24, 36, 54, 78, 108, 144, 186, 240, 312, 408, 540, 576},
    {0, 12, 24, 36, 54, 78, 108, 144, 186, 240, 312, 402, 522, 576},
    {0, 12, 24, 36, 54, 78, 108, 144, 186, 240, 312, 402, 522, 576},
    {0, 12, 24, 36, 54, 78, 108, 144, 186, 240, 312, 402, 522, 576},
    {0, 24, 48, 72, 108, 156, 216, 288, 372, 480, 486, 492, 498, 576},
};
/// The highest subband a band can touch (the reference's limits).
static const int kL3LongLimit[9][23] = {
    {1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 4, 5, 6, 7, 8, 10, 12, 14, 17, 20, 24,
     32},
    {1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 4, 5, 6, 7, 8, 10, 11, 14, 16, 19, 22,
     32},
    {1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4, 5, 5, 7, 8, 10, 12, 14, 17, 21, 26, 31,
     32},
    {1, 1, 2, 2, 2, 3, 3, 3, 4, 5, 5, 6, 7, 9, 10, 12, 14, 17, 20, 23, 27,
     30, 32},
    {1, 1, 2, 2, 2, 3, 3, 3, 4, 5, 5, 6, 7, 8, 10, 12, 14, 16, 19, 23, 27,
     31, 32},
    {1, 1, 2, 2, 2, 3, 3, 3, 4, 5, 5, 6, 7, 9, 10, 12, 14, 17, 20, 23, 27,
     30, 32},
    {1, 1, 2, 2, 2, 3, 3, 3, 4, 5, 5, 6, 7, 9, 10, 12, 14, 17, 20, 23, 27,
     30, 32},
    {1, 1, 2, 2, 2, 3, 3, 3, 4, 5, 5, 6, 7, 9, 10, 12, 14, 17, 20, 23, 27,
     30, 32},
    {1, 2, 2, 3, 4, 4, 5, 6, 7, 8, 10, 12, 14, 16, 20, 23, 27, 32, 32, 32,
     32, 32, 32},
};
static const int kL3ShortLimit[9][14] = {
    {0, 1, 2, 2, 3, 4, 5, 7, 9, 11, 14, 18, 23, 32},
    {0, 1, 2, 2, 3, 4, 5, 7, 9, 11, 14, 17, 21, 32},
    {0, 1, 2, 2, 3, 4, 5, 7, 10, 13, 18, 23, 30, 32},
    {0, 1, 2, 2, 3, 4, 6, 7, 10, 13, 17, 22, 29, 32},
    {0, 1, 2, 2, 3, 5, 6, 8, 11, 14, 18, 23, 30, 32},
    {0, 1, 2, 2, 3, 5, 6, 8, 11, 14, 18, 23, 29, 32},
    {0, 1, 2, 2, 3, 5, 6, 8, 11, 14, 18, 23, 29, 32},
    {0, 1, 2, 2, 3, 5, 6, 8, 11, 14, 18, 23, 29, 32},
    {0, 2, 3, 4, 6, 9, 12, 16, 21, 27, 27, 28, 28, 32},
};

static constexpr double kL3Pi = 3.14159265358979323846;

/// The derived tables: the 4/3-power curve, alias-reduction factors,
/// intensity ratios, the IMDCT windows and matrices, and each rate's
/// band walk maps (count, first position, window group, band).
struct L3Derived {
    struct MapEnt {
        int mc = 0, pos = 0, lwin = 3, cb = 0;
    };
    double ispow[8207] = {};
    double aa_cs[8] = {}, aa_ca[8] = {};
    double tan11[16] = {}, tan21[16] = {}, tan12[16] = {}, tan22[16] = {};
    double is_lsf[2][2][32] = {};  ///< LSF intensity ratios [sfc&1][ch][pos]
    double win[4][36] = {};
    double imdct36[36][18] = {};
    double imdct12[12][6] = {};
    int long_diff[9][22] = {};
    int short_diff[9][13] = {};
    MapEnt mixed[9][38] = {};
    int nmixed[9] = {};
    MapEnt pure[9][39] = {};
    int npure[9] = {};
    struct LongEnt {
        int mc = 0, cb = 0;
    };
    LongEnt lng[9][22] = {};

    L3Derived() {
        for (int i = 0; i < 8207; ++i)
            ispow[i] = i ? std::pow(double(i), 4.0 / 3.0) : 0.0;
        static const double kCi[8] = {-0.6, -0.535, -0.33, -0.185, -0.095,
                                      -0.041, -0.0142, -0.0037};
        for (int i = 0; i < 8; ++i) {
            const double sq = std::sqrt(1.0 + kCi[i] * kCi[i]);
            aa_cs[i] = 1.0 / sq;
            aa_ca[i] = kCi[i] / sq;
        }
        for (int i = 0; i < 16; ++i) {
            if (i > 11) {
                tan11[i] = tan11[i - 12];
                tan21[i] = tan21[i - 12];
                tan12[i] = tan12[i - 12];
                tan22[i] = tan22[i - 12];
            } else if (i == 6) {
                tan11[i] = 1.0;
                tan21[i] = 0.0;
                tan12[i] = std::sqrt(2.0);
                tan22[i] = 0.0;
            } else if (i == 9) {
                tan11[i] = -1e30;
                tan21[i] = 1e30;
                tan12[i] = -1e30;
                tan22[i] = 1e30;
            } else {
                const double t = std::tan(i * kL3Pi / 12.0);
                tan11[i] = t / (1.0 + t);
                tan21[i] = 1.0 / (1.0 + t);
                tan12[i] = std::sqrt(2.0) * t / (1.0 + t);
                tan22[i] = std::sqrt(2.0) / (1.0 + t);
            }
        }
        for (int i = 0; i < 32; ++i) {
            for (int j = 0; j < 2; ++j) {
                const int e = -(j + 1) * ((i + 1) >> 1);
                const double f = std::pow(2.0, e / 4.0);
                const int k = i & 1;
                is_lsf[j][k][i] = 1.0;
                is_lsf[j][k ^ 1][i] = f;
            }
        }
        for (int i = 0; i < 36; ++i)
            win[0][i] = std::sin(kL3Pi / 36.0 * (i + 0.5));
        for (int i = 0; i < 18; ++i)
            win[1][i] = std::sin(kL3Pi / 36.0 * (i + 0.5));
        for (int i = 18; i < 24; ++i) win[1][i] = 1.0;
        for (int i = 24; i < 30; ++i)
            win[1][i] = std::sin(kL3Pi / 12.0 * (i + 0.5 - 18));
        for (int i = 6; i < 12; ++i)
            win[3][i] = std::sin(kL3Pi / 12.0 * (i + 0.5 - 6));
        for (int i = 12; i < 18; ++i) win[3][i] = 1.0;
        for (int i = 18; i < 36; ++i)
            win[3][i] = std::sin(kL3Pi / 36.0 * (i + 0.5));
        for (int i = 0; i < 12; ++i)
            win[2][i] = std::sin(kL3Pi / 12.0 * (i + 0.5));
        for (int n = 0; n < 36; ++n)
            for (int k = 0; k < 18; ++k)
                imdct36[n][k] = std::cos((kL3Pi / 36.0) *
                                         (n + 0.5 + 9.0) * (2 * k + 1));
        for (int n = 0; n < 12; ++n)
            for (int k = 0; k < 6; ++k)
                imdct12[n][k] = std::cos((kL3Pi / 12.0) *
                                         (n + 0.5 + 3.0) * (2 * k + 1));
        for (int r = 0; r < 9; ++r) {
            for (int i = 0; i < 22; ++i)
                long_diff[r][i] = kL3LongIdx[r][i + 1] - kL3LongIdx[r][i];
            for (int i = 0; i < 13; ++i)
                short_diff[r][i] =
                    (kL3ShortIdx[r][i + 1] - kL3ShortIdx[r][i]) / 3;
            int n = 0, at = 0;
            // A mixed block's long part spans eight bands at MPEG-1
            // rates and six at the LSF rates.
            const int nlong = r < 3 ? 8 : 6;
            for (int cb = 0; cb < nlong; ++cb) {
                mixed[r][n++] = {long_diff[r][cb] / 2, at, 3, cb};
                at += long_diff[r][cb];
            }
            for (int cb = 3; cb < 13; ++cb) {
                const int half = short_diff[r][cb] / 2;
                for (int lwin = 0; lwin < 3; ++lwin)
                    mixed[r][n++] = {half, at + lwin, lwin, cb};
                at += 6 * half;
            }
            nmixed[r] = n;
            n = 0;
            at = 0;
            for (int cb = 0; cb < 13; ++cb) {
                const int half = short_diff[r][cb] / 2;
                for (int lwin = 0; lwin < 3; ++lwin)
                    pure[r][n++] = {half, at + lwin, lwin, cb};
                at += 6 * half;
            }
            npure[r] = n;
            for (int cb = 0; cb < 22; ++cb)
                lng[r][cb] = {long_diff[r][cb] / 2, cb};
        }
    }
};

const L3Derived& l3_derived() {
    static const L3Derived derived;
    return derived;
}

/// The sampling-rate index the band tables are keyed by (44100, 48000,
/// 32000, 22050, 24000, 16000, 11025, 12000, 8000), or -1 for a rate with
/// no Layer III tables.
int l3_rate_index(uint32_t hertz) {
    switch (hertz) {
        case 44100: return 0;
        case 48000: return 1;
        case 32000: return 2;
        case 22050: return 3;
        case 24000: return 4;
        case 16000: return 5;
        case 11025: return 6;
        case 12000: return 7;
        case 8000: return 8;
    }
    return -1;
}

/// One granule's side information and decode bookkeeping.
struct L3GrInfo {
    unsigned p23 = 0;       ///< part2+3 length in bits
    unsigned bv = 0;        ///< big_values (pairs), clamped to 288
    unsigned gg = 0;        ///< global gain
    unsigned sfc = 0;       ///< scalefac_compress
    bool lsf = false;       ///< MPEG-2/2.5 frame (one granule, LSF tables)
    unsigned bt = 0;        ///< block type (0 long, 1 start, 2 short, 3 stop)
    bool mixed = false;     ///< mixed_block_flag
    unsigned ts[3] = {};    ///< table_select per region
    bool pre = false;       ///< preflag (read for every granule)
    unsigned sss = 0;       ///< scalefac_scale
    unsigned c1 = 0;        ///< count1table_select
    unsigned fullgain[3] = {};
    unsigned r1 = 0, r2 = 0;  ///< region boundaries in pairs
    int maxband[3] = {};    ///< last nonzero short band per window group
    int maxbandl = 0;       ///< last nonzero long band
    int maxb = 0;           ///< highest subband touched, plus one
    bool nois[39] = {};     ///< right scalefactor 7: no intensity there
};

/// Walks one Huffman tree; on a leaf reports the packed x/y nibbles.
/// False when the walk runs off the tree (a malformed stream).
bool l3_huff_walk(MpegBits& br, const short* tab, std::size_t size,
                  int& x, int& y) {
    std::size_t pos = 0;
    for (;;) {
        if (pos >= size) return false;
        const int e = tab[pos];
        if (e >= 0) {
            x = (e >> 4) & 0xF;
            y = e & 0xF;
            return true;
        }
        pos += br.read(1) ? std::size_t(1 - e) : std::size_t(1);
    }
}

/// One big-values pair, linbits and signs interleaved x then y, already
/// through the 4/3-power curve.
void l3_pair_values(MpegBits& br, unsigned tabidx, double& vx, double& vy) {
    const L3Derived& d = l3_derived();
    vx = vy = 0.0;
    if (tabidx == 0 || tabidx == 4 || tabidx == 14) return;
    static const short* const kTabs[32] = {
        kL3Tab0,
        kL3Tab1,
        kL3Tab2,
        kL3Tab3,
        kL3Tab4,
        kL3Tab5,
        kL3Tab6,
        kL3Tab7,
        kL3Tab8,
        kL3Tab9,
        kL3Tab10,
        kL3Tab11,
        kL3Tab12,
        kL3Tab13,
        kL3Tab14,
        kL3Tab15,
        kL3Tab16,
        kL3Tab17,
        kL3Tab18,
        kL3Tab19,
        kL3Tab20,
        kL3Tab21,
        kL3Tab22,
        kL3Tab23,
        kL3Tab24,
        kL3Tab25,
        kL3Tab26,
        kL3Tab27,
        kL3Tab28,
        kL3Tab29,
        kL3Tab30,
        kL3Tab31
    };
    static const std::size_t kSizes[32] = {
        1, 7, 17, 17, 1, 31, 31, 71, 71, 71, 127, 127, 127, 511, 1, 511, 511, 511, 511, 511, 511, 511, 511, 511, 511, 511, 511, 511, 511, 511, 511, 511
    };
    int x = 0, y = 0;
    if (!l3_huff_walk(br, kTabs[tabidx], kSizes[tabidx], x, y)) x = y = 0;
    const int lb = kL3Linbits[tabidx];
    if (x == 15 && lb) {
        x += int(br.read(unsigned(lb)));
        vx = (br.read(1) ? -1.0 : 1.0) * d.ispow[x];
    } else if (x) {
        vx = (br.read(1) ? -1.0 : 1.0) * d.ispow[x];
    }
    if (y == 15 && lb) {
        y += int(br.read(unsigned(lb)));
        vy = (br.read(1) ? -1.0 : 1.0) * d.ispow[y];
    } else if (y) {
        vy = (br.read(1) ? -1.0 : 1.0) * d.ispow[y];
    }
}

/// One count1 quad's set-sample mask (the y nibble of the count1 trees).
int l3_count1_mask(MpegBits& br, unsigned sel) {
    static const short* const kTabs[2] = {kL3TabC0, kL3TabC1};
    static const std::size_t kSizes[2] = {sizeof(kL3TabC0) / sizeof(short),
                                          sizeof(kL3TabC1) / sizeof(short)};
    int x = 0, y = 0;
    if (!l3_huff_walk(br, kTabs[sel & 1], kSizes[sel & 1], x, y)) return 0;
    return y;
}

/// The scalefactor bit lengths per scalefac_compress (MPEG-1).
static const int kL3Slen[2][16] = {
    {0, 0, 0, 0, 3, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4},
    {0, 1, 2, 3, 0, 1, 2, 3, 1, 2, 3, 1, 2, 3, 2, 3},
};
static const int kL3Pretab[22] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
                                  1, 1, 1, 2, 2, 3, 3, 3, 2, 0};

/// The LSF scalefactor counts per (class, block kind, slen group): the
/// long-block, pure-short and mixed layouts of each compress class.
static const int kL3LsfNsf[6][3][4] = {
    {{6, 5, 5, 5}, {9, 9, 9, 9}, {6, 9, 9, 9}},
    {{6, 5, 7, 3}, {9, 9, 12, 6}, {6, 9, 12, 6}},
    {{11, 10, 0, 0}, {18, 18, 0, 0}, {15, 18, 0, 0}},
    {{7, 7, 7, 0}, {12, 12, 12, 0}, {6, 15, 12, 0}},
    {{6, 6, 6, 3}, {12, 9, 9, 6}, {6, 12, 9, 6}},
    {{8, 8, 5, 0}, {15, 12, 9, 0}, {6, 18, 9, 0}},
};

/// Splits an LSF scalefac_compress into the four field widths the
/// reference's mixed-radix expansion produces.
void l3_lsf_expand(int* slen, int sf, int n1, int n2, int n3) {
    auto split = [&sf](int n, int& dst) {
        if (n == 3) {
            const int m = (sf * 171) >> 9;
            dst = sf - 3 * m;
            sf = m;
        } else if (n == 4) {
            dst = sf & 3;
            sf >>= 2;
        } else if (n == 5) {
            const int m = (sf * 205) >> 10;
            dst = sf - 5 * m;
            sf = m;
        } else if (n == 6) {
            const int m = (sf * 171) >> 10;
            dst = sf - 6 * m;
            sf = m;
        } else {
            dst = 0;
        }
    };
    split(n3, slen[3]);
    split(n2, slen[2]);
    split(n1, slen[1]);
    slen[0] = sf;
}

/// Reads one granule's scalefactors into the channel's persistent array
/// (scfsi >= 0 keeps the named band groups from the granule before).
/// LSF frames carry no scfsi: their 9-bit compress expands to the field
/// widths, and an all-ones field is marked in bad[] as an illegal
/// intensity position.
void l3_read_scalefactors(MpegBits& br, L3GrInfo& gr, int* scf, bool* bad,
                          int scfsi, bool intensity_right) {
    if (gr.lsf) {
        const int tindex = gr.bt == 2 ? (gr.mixed ? 2 : 1) : 0;
        int slen[4] = {};
        int tindex2 = 0;
        int sf = int(gr.sfc);
        if (intensity_right) {
            sf >>= 1;
            if (sf < 180) {
                l3_lsf_expand(slen, sf, 6, 6, 0);
                tindex2 = 3;
            } else if (sf < 244) {
                l3_lsf_expand(slen, sf - 180, 4, 4, 0);
                tindex2 = 4;
            } else {
                l3_lsf_expand(slen, sf - 244, 3, 0, 0);
                tindex2 = 5;
            }
        } else if (sf < 400) {
            l3_lsf_expand(slen, sf, 5, 4, 4);
            tindex2 = 0;
        } else if (sf < 500) {
            l3_lsf_expand(slen, sf - 400, 5, 4, 0);
            tindex2 = 1;
        } else {
            l3_lsf_expand(slen, sf - 500, 3, 0, 0);
            tindex2 = 2;
            gr.pre = true;
        }
        int j = 0;
        for (int k = 0; k < 4; ++k) {
            const int n = kL3LsfNsf[tindex2][tindex][k];
            const int sl = slen[k];
            for (int i = 0; i < n; ++i, ++j) {
                if (sl) {
                    const int v = int(br.read(unsigned(sl)));
                    scf[j] = v;
                    bad[j] = v == (1 << sl) - 1;
                } else {
                    scf[j] = 0;
                    bad[j] = false;
                }
            }
        }
        for (; j < 39; ++j) {
            scf[j] = 0;
            bad[j] = false;
        }
        return;
    }
    const int num0 = kL3Slen[0][gr.sfc];
    const int num1 = kL3Slen[1][gr.sfc];
    int idx = 0;
    if (gr.bt == 2) {
        int rem = 18;
        if (gr.mixed) {
            for (int i = 0; i < 8; ++i) scf[idx++] = int(br.read(unsigned(num0)));
            rem = 9;
        }
        for (int i = 0; i < rem; ++i) scf[idx++] = int(br.read(unsigned(num0)));
        for (int i = 0; i < 18; ++i) scf[idx++] = int(br.read(unsigned(num1)));
        scf[idx] = scf[idx + 1] = scf[idx + 2] = 0;
        return;
    }
    if (scfsi < 0) {
        for (int i = 0; i < 11; ++i) scf[idx++] = int(br.read(unsigned(num0)));
        for (int i = 0; i < 10; ++i) scf[idx++] = int(br.read(unsigned(num1)));
        scf[idx] = 0;
        return;
    }
    if (!(scfsi & 8)) {
        for (int i = 0; i < 6; ++i) scf[idx++] = int(br.read(unsigned(num0)));
    } else {
        idx += 6;
    }
    if (!(scfsi & 4)) {
        for (int i = 0; i < 5; ++i) scf[idx++] = int(br.read(unsigned(num0)));
    } else {
        idx += 5;
    }
    if (!(scfsi & 2)) {
        for (int i = 0; i < 5; ++i) scf[idx++] = int(br.read(unsigned(num1)));
    } else {
        idx += 5;
    }
    if (!(scfsi & 1)) {
        for (int i = 0; i < 5; ++i) scf[idx++] = int(br.read(unsigned(num1)));
    } else {
        idx += 5;
    }
    scf[idx] = 0;
}

/// Huffman-decodes one granule into requantized samples in the
/// subband-major layout the alias reduction expects, tracking the last
/// nonzero band per window group. A count1 quad that runs past the
/// granule's length is rewound and dropped whole, as the reference does.
bool l3_dequantize(MpegBits& br, double* xr, const int* scf, L3GrInfo& gr,
                   unsigned rate_idx, int ms_adj,
                   std::size_t budget_end) {
    const L3Derived& d = l3_derived();
    for (int i = 0; i < 576; ++i) xr[i] = 0.0;
    if (gr.p23 == 0) {
        gr.maxband[0] = gr.maxband[1] = gr.maxband[2] =
            (gr.bt == 2 && gr.mixed) ? 3 : 0;
        gr.maxbandl = 0;
        gr.maxb = gr.maxband[0] ? kL3ShortLimit[rate_idx][gr.maxband[0]]
                                : kL3LongLimit[rate_idx][0];
        return true;
    }
    const unsigned bv = gr.bv;
    const int shift = 1 + int(gr.sss);
    const int ggain = int(gr.gg) + ms_adj;
    auto gain = [&](int scf_plus) {
        return std::pow(2.0, -0.25 * (double((scf_plus << shift) - ggain + 210)));
    };
    int l[3];
    if (bv <= gr.r1) {
        l[0] = int(bv); l[1] = 0; l[2] = 0;
    } else if (bv <= gr.r2) {
        l[0] = int(gr.r1); l[1] = int(bv - gr.r1); l[2] = 0;
    } else {
        l[0] = int(gr.r1); l[1] = int(gr.r2 - gr.r1); l[2] = int(bv - gr.r2);
    }
    int quads = int(((576 >> 1) - bv) >> 1);
    if (gr.bt == 2) {
        const L3Derived::MapEnt* mmap =
            gr.mixed ? d.mixed[rate_idx] : d.pure[rate_idx];
        const int nmap = gr.mixed ? d.nmixed[rate_idx] : d.npure[rate_idx];
        int maxbnd[4] = {gr.mixed ? 2 : -1, gr.mixed ? 2 : -1,
                         gr.mixed ? 2 : -1, -1};
        int scfi = 0, mi = 0, mc = 0, pos = 0, lwin = 3, cb = 0, step = 3;
        double v = 0.0;
        auto load = [&]() -> bool {
            if (mi >= nmap) return false;
            const L3Derived::MapEnt e = mmap[mi++];
            mc = e.mc; pos = e.pos; lwin = e.lwin; cb = e.cb;
            const int g = scf[scfi++];
            if (lwin == 3) {
                v = gain(g);
                step = 1;
            } else {
                const int fg = int(gr.fullgain[lwin]) + (g << shift);
                v = std::pow(2.0, -0.25 * double(fg - ggain + 210));
                step = 3;
            }
            return true;
        };
        const int total = l[0] + l[1];
        for (int pi = 0; pi < total; ++pi) {
            if (mc == 0 && !load()) return false;
            --mc;
            double vx = 0.0, vy = 0.0;
            l3_pair_values(br, gr.ts[pi < l[0] ? 0 : 1], vx, vy);
            if (vx != 0.0) {
                maxbnd[lwin] = cb;
                xr[pos] = vx * v;
            }
            pos += step;
            if (vy != 0.0) {
                maxbnd[lwin] = cb;
                xr[pos] = vy * v;
            }
            pos += step;
        }
        while (quads > 0 && br.pos < budget_end) {
            const std::size_t saved = br.pos;
            const int a = l3_count1_mask(br, gr.c1);
            int written[4] = {};
            int written_cb[4] = {};
            int written_lwin[4] = {};
            int nw = 0;
            for (int i = 0; i < 4; ++i) {
                if (!(i & 1)) {
                    if (mc == 0 && !load()) return false;
                    --mc;
                }
                if (a & (0x8 >> i)) {
                    xr[pos] = (br.read(1) ? -1.0 : 1.0) * v;
                    written[nw] = pos;
                    written_cb[nw] = cb;
                    written_lwin[nw] = lwin;
                    ++nw;
                }
                pos += step;
            }
            if (br.pos > budget_end) {
                br.pos = saved;
                for (int i = 0; i < nw; ++i) xr[written[i]] = 0.0;
                break;
            }
            // Count-1 samples count toward the touched bands too: the
            // joint-stereo ranges below are keyed to them, and a granule
            // whose big-values stop early still fills higher bands here.
            for (int i = 0; i < nw; ++i) maxbnd[written_lwin[i]] = written_cb[i];
            --quads;
        }
        gr.maxband[0] = maxbnd[0] + 1;
        gr.maxband[1] = maxbnd[1] + 1;
        gr.maxband[2] = maxbnd[2] + 1;
        gr.maxbandl = maxbnd[3] + 1;
        const int rmax = std::max({maxbnd[0], maxbnd[1], maxbnd[2]}) + 1;
        gr.maxb = rmax ? kL3ShortLimit[rate_idx][rmax]
                       : kL3LongLimit[rate_idx][gr.maxbandl];
        return true;
    }
    const L3Derived::LongEnt* mmap = d.lng[rate_idx];
    int scfi = 0, bandi = 0, mc = 0, cb = 0, maxbandl = -1, pos = 0;
    double v = 0.0;
    auto load = [&]() -> bool {
        if (bandi >= 22) return false;
        const L3Derived::LongEnt e = mmap[bandi++];
        mc = e.mc;
        cb = e.cb;
        const int sc = scf[scfi++] + (gr.pre ? kL3Pretab[cb] : 0);
        v = gain(sc);
        return true;
    };
    for (int region = 0; region < 3; ++region) {
        for (int pi = 0; pi < l[region]; ++pi) {
            if (mc == 0 && !load()) return false;
            --mc;
            double vx = 0.0, vy = 0.0;
            l3_pair_values(br, gr.ts[region], vx, vy);
            if (vx != 0.0) {
                maxbandl = cb;
                xr[pos] = vx * v;
            }
            ++pos;
            if (vy != 0.0) {
                maxbandl = cb;
                xr[pos] = vy * v;
            }
            ++pos;
        }
    }
    while (quads > 0 && br.pos < budget_end) {
        const std::size_t saved = br.pos;
        const int a = l3_count1_mask(br, gr.c1);
        int written[4] = {};
        int written_cb[4] = {};
        int nw = 0;
        for (int i = 0; i < 4; ++i) {
            if (!(i & 1)) {
                if (mc == 0 && !load()) return false;
                --mc;
            }
            if (a & (0x8 >> i)) {
                xr[pos] = (br.read(1) ? -1.0 : 1.0) * v;
                written[nw] = pos;
                written_cb[nw] = cb;
                ++nw;
            }
            ++pos;
        }
        if (br.pos > budget_end) {
            br.pos = saved;
            for (int i = 0; i < nw; ++i) xr[written[i]] = 0.0;
            break;
        }
        for (int i = 0; i < nw; ++i) maxbandl = written_cb[i];
        --quads;
    }
    gr.maxbandl = maxbandl + 1;
    gr.maxb = kL3LongLimit[rate_idx][gr.maxbandl];
    return true;
}

/// Intensity stereo: the left channel's samples in the bands above the
/// right channel's last nonzero band are split by the right channel's
/// scalefactors read as positions. Called after any mid/side unmixing.
void l3_i_stereo(double* xr0, double* xr1, const int* scf,
                 const bool* bad, const L3GrInfo& gr, unsigned rate_idx,
                 bool ms) {
    const L3Derived& d = l3_derived();
    if (gr.lsf) {
        // The LSF form walks the bands top-down: a band whose right
        // samples are nonzero ends intensity for the bands below (per
        // window for short blocks), while an illegal position merely
        // skips its own band. Ratios come from the power table keyed by
        // the compress value's low bit, not the MPEG-1 tangents.
        const double* tab0 = d.is_lsf[gr.sfc & 1][0];
        const double* tab1 = d.is_lsf[gr.sfc & 1][1];
        auto apply_short = [&](int sfb, int lwin, int si) {
            const int sb = d.short_diff[rate_idx][sfb];
            const double t0 = tab0[scf[si]], t1 = tab1[scf[si]];
            int idx = kL3ShortIdx[rate_idx][sfb] + lwin;
            for (int i = 0; i < sb; ++i) {
                const double v = xr0[idx];
                xr0[idx] = v * t0;
                xr1[idx] = v * t1;
                idx += 3;
            }
        };
        auto apply_long = [&](int sfb, int si) {
            const int sb = d.long_diff[rate_idx][sfb];
            const double t0 = tab0[scf[si]], t1 = tab1[scf[si]];
            int idx = kL3LongIdx[rate_idx][sfb];
            for (int i = 0; i < sb; ++i) {
                const double v = xr0[idx];
                xr0[idx] = v * t0;
                xr1[idx] = v * t1;
                ++idx;
            }
        };
        if (gr.bt == 2) {
            const int ss = gr.mixed ? 3 : 0;
            const int le = gr.mixed ? 6 : 0;
            bool found[3] = {};
            for (int sfb = 12; sfb >= ss; --sfb) {
                const int base =
                    (sfb >= 11) ? (le + 3 * (12 - ss)) : (le + 3 * (sfb - ss));
                for (int lwin = 0; lwin < 3; ++lwin) {
                    if (found[lwin]) continue;
                    if (sfb < gr.maxband[lwin]) {
                        found[lwin] = true;
                        continue;
                    }
                    const int si = base + lwin;
                    if (bad[si] || scf[si] >= 32) continue;
                    apply_short(sfb, lwin, si);
                }
            }
            if (gr.mixed && !found[0] && !found[1] && !found[2]) {
                for (int sfb = le - 1; sfb >= 0; --sfb) {
                    if (sfb < gr.maxbandl) break;
                    if (bad[sfb] || scf[sfb] >= 32) continue;
                    apply_long(sfb, sfb);
                }
            }
            return;
        }
        for (int sfb = 21; sfb >= 0; --sfb) {
            if (sfb < gr.maxbandl) break;
            const int si = sfb == 21 ? 20 : sfb;
            if (bad[si] || scf[si] >= 32) continue;
            apply_long(sfb, si);
        }
        return;
    }
    const double* tab1 = ms ? d.tan12 : d.tan11;
    const double* tab2 = ms ? d.tan22 : d.tan21;
    constexpr int nlb = 8;
    if (gr.bt == 2) {
        bool do_l = false;
        int msfb = 0;
        if (gr.mixed) {
            do_l = true;
            msfb = 3;
        }
        for (int lwin = 0; lwin < 3; ++lwin) {
            int sfb = gr.maxband[lwin];
            if (sfb > 3) do_l = false;
            while (sfb < 12) {
                const int si = gr.mixed ? (nlb + 3 * (sfb - msfb) + lwin)
                                        : (sfb * 3 + lwin);
                if (!gr.nois[si]) {
                    const int is_p = scf[si];
                    const int sb = d.short_diff[rate_idx][sfb];
                    int idx = kL3ShortIdx[rate_idx][sfb] + lwin;
                    const double t1 = tab1[is_p], t2 = tab2[is_p];
                    for (int i = 0; i < sb; ++i) {
                        const double v = xr0[idx];
                        xr0[idx] = v * t1;
                        xr1[idx] = v * t2;
                        idx += 3;
                    }
                }
                ++sfb;
            }
            const int si = gr.mixed ? (nlb + 3 * (11 - msfb) + lwin)
                                    : (11 * 3 + lwin);
            if (gr.maxband[lwin] <= 12 && !gr.nois[si]) {
                const int sb = d.short_diff[rate_idx][12];
                int idx = kL3ShortIdx[rate_idx][12] + lwin;
                const double t1 = tab1[scf[si]], t2 = tab2[scf[si]];
                for (int i = 0; i < sb; ++i) {
                    const double v = xr0[idx];
                    xr0[idx] = v * t1;
                    xr1[idx] = v * t2;
                    idx += 3;
                }
            }
        }
        if (do_l) {
            int sfb = gr.maxbandl;
            if (sfb > 21) return;
            int idx = kL3LongIdx[rate_idx][sfb];
            while (sfb < nlb) {
                const int sb = d.long_diff[rate_idx][sfb];
                if (!gr.nois[sfb]) {
                    const double t1 = tab1[scf[sfb]], t2 = tab2[scf[sfb]];
                    for (int i = 0; i < sb; ++i) {
                        const double v = xr0[idx];
                        xr0[idx] = v * t1;
                        xr1[idx] = v * t2;
                        ++idx;
                    }
                } else {
                    idx += sb;
                }
                ++sfb;
            }
        }
        return;
    }
    int sfb = gr.maxbandl;
    if (sfb > 21) return;
    int idx = kL3LongIdx[rate_idx][sfb];
    while (sfb < 21) {
        const int sb = d.long_diff[rate_idx][sfb];
        if (!gr.nois[sfb]) {
            const double t1 = tab1[scf[sfb]], t2 = tab2[scf[sfb]];
            for (int i = 0; i < sb; ++i) {
                const double v = xr0[idx];
                xr0[idx] = v * t1;
                xr1[idx] = v * t2;
                ++idx;
            }
        } else {
            idx += sb;
        }
        ++sfb;
    }
    if (!gr.nois[20]) {
        const double t1 = tab1[scf[20]], t2 = tab2[scf[20]];
        for (int i = 0; i < d.long_diff[rate_idx][21]; ++i) {
            const double v = xr0[idx];
            xr0[idx] = v * t1;
            xr1[idx] = v * t2;
            ++idx;
        }
    }
}

/// Alias reduction between neighbouring subbands (the reference's
/// butterflies over the eight boundary samples of each pair below the
/// granule's highest touched subband; pure short blocks skip it).
void l3_antialias(double* xr, const L3GrInfo& gr) {
    const L3Derived& d = l3_derived();
    int sblim = 0;
    if (gr.bt == 2) {
        if (!gr.mixed) return;
        sblim = 1;
    } else {
        // The reference butterflies every subband pair, not only those
        // below the granule's highest touched band: the pair at that
        // boundary still scales the nonzero band below it (the upper
        // side reads as zero), which quiet granules at a stream's head
        // and tail make audible in the first and last samples.
        sblim = 31;
    }
    for (int sb = 0; sb < sblim; ++sb) {
        double* lo = xr + sb * 18;
        double* hi = xr + (sb + 1) * 18;
        for (int ss = 0; ss < 8; ++ss) {
            const double bu = lo[17 - ss];
            const double bd = hi[ss];
            lo[17 - ss] = bu * d.aa_cs[ss] - bd * d.aa_ca[ss];
            hi[ss] = bd * d.aa_cs[ss] + bu * d.aa_ca[ss];
        }
    }
}

/// The cross-frame decoder state: the bit reservoir (main-data segments
/// concatenated, byte aligned), the hybrid overlap accumulator, the
/// granule counter it is keyed to, and each channel's scalefactors.
struct L3State {
    std::vector<uint8_t> reservoir;
    double acc[2][32][36] = {};
    long granule = 0;
    int scf[2][39] = {};
    bool scf_bad[2][39] = {};  ///< LSF all-ones scalefactors, per channel
};

/// Adds one granule's IMDCT output into the overlap accumulator at its
/// absolute time position (long blocks at 18g-18, the three short
/// sub-blocks at 18g-12+6*lwin, mixed blocks long in subbands 0-1).
void l3_hybrid_add(L3State& st, const double* xr, const L3GrInfo& gr,
                   unsigned ch) {
    const L3Derived& d = l3_derived();
    const long g = st.granule;
    const long base = 18 * (g - 1);
    auto place = [&](int sb, long start_abs, const double* vals, int n) {
        const long i0 = start_abs - base;
        for (int i = 0; i < n; ++i) st.acc[ch][sb][i0 + i] += vals[i];
    };
    double y[36];
    if (gr.bt == 2) {
        int start_sb = 0;
        if (gr.mixed) {
            for (int sb = 0; sb < 2; ++sb) {
                for (int n = 0; n < 36; ++n) {
                    double s = 0.0;
                    for (int k = 0; k < 18; ++k)
                        s += d.imdct36[n][k] * xr[sb * 18 + k];
                    y[n] = d.win[0][n] * s;
                }
                place(sb, 18 * g - 18, y, 36);
            }
            start_sb = 2;
        }
        for (int sb = start_sb; sb < 32; ++sb) {
            for (int lwin = 0; lwin < 3; ++lwin) {
                double coef[6];
                for (int k = 0; k < 6; ++k) coef[k] = xr[sb * 18 + lwin + 3 * k];
                double vals[12];
                for (int n = 0; n < 12; ++n) {
                    double s = 0.0;
                    for (int k = 0; k < 6; ++k) s += d.imdct12[n][k] * coef[k];
                    vals[n] = d.win[2][n] * s;
                }
                place(sb, 18 * g - 12 + 6 * lwin, vals, 12);
            }
        }
        return;
    }
    for (int sb = 0; sb < 32; ++sb) {
        for (int n = 0; n < 36; ++n) {
            double s = 0.0;
            for (int k = 0; k < 18; ++k)
                s += d.imdct36[n][k] * xr[sb * 18 + k];
            y[n] = d.win[gr.bt][n] * s;
        }
        place(sb, 18 * g - 18, y, 36);
    }
}

/// Takes the accumulator's first half as this granule's hybrid output
/// (frequency-inverted where subband and sample are both odd, as the
/// synthesis expects), then shifts the second half down.
void l3_hybrid_emit(L3State& st, unsigned ch, double out[32][18]) {
    for (int sb = 0; sb < 32; ++sb) {
        for (int ss = 0; ss < 18; ++ss) {
            double v = st.acc[ch][sb][ss];
            if ((sb & 1) && (ss & 1)) v = -v;
            out[sb][ss] = v;
        }
        for (int ss = 0; ss < 18; ++ss)
            st.acc[ch][sb][ss] = st.acc[ch][sb][18 + ss];
        for (int ss = 18; ss < 36; ++ss) st.acc[ch][sb][ss] = 0.0;
    }
}

/// Decodes one Layer III frame: appends its main-data segment to the
/// reservoir, then Huffman-decodes its granules (two at MPEG-1 rates,
/// one in the LSF extension; unless this is
/// the stream's Xing/Info header frame, whose granules are silent filler
/// the reservoir still needs), appending eighteen 32-band blocks per
/// granule for the shared synthesis.
bool l3_decode_frame(const uint8_t* data, std::size_t offset,
                     std::size_t frame_size, const MpegFrameHeader& header,
                     L3State& state, bool header_frame,
                     std::vector<MpegGranule>& granules,
                     std::string& error) {
    const int rate_idx = l3_rate_index(header.samplerate_hz);
    if (rate_idx < 0) {
        error = "a Layer III frame's sampling rate has no band tables";
        return false;
    }
    const unsigned stereo = header.stereo;
    const std::size_t crc_bytes = header.crc ? 2 : 0;
    const uint8_t* payload = data + offset + 4 + crc_bytes;
    const std::size_t payload_len = frame_size - 4 - crc_bytes;
    MpegBits side;
    side.data = payload;
    side.size = payload_len;
    const bool lsf = header.lsf;
    unsigned mdb = 0;
    int scfsi[2] = {-1, -1};
    if (lsf) {
        mdb = side.read(8);
        (void)side.read(stereo);
    } else {
        mdb = side.read(9);
        (void)side.read(stereo == 2 ? 3 : 5);
        for (unsigned ch = 0; ch < stereo; ++ch) scfsi[ch] = int(side.read(4));
    }
    const int ngrn = lsf ? 1 : 2;
    L3GrInfo infos[2][2];
    for (int grn = 0; grn < ngrn; ++grn) {
        for (unsigned ch = 0; ch < stereo; ++ch) {
            L3GrInfo& g = infos[grn][ch];
            g.p23 = side.read(12);
            const unsigned bv = side.read(9);
            g.bv = bv > 288 ? 288 : bv;
            g.gg = side.read(8);
            g.lsf = lsf;
            g.sfc = side.read(lsf ? 9 : 4);
            if (g.p23 == 0) g.sfc = 0;
            if (side.read(1)) {
                g.bt = side.read(2);
                g.mixed = side.read(1) != 0;
                g.ts[0] = side.read(5);
                g.ts[1] = side.read(5);
                for (int k = 0; k < 3; ++k) g.fullgain[k] = side.read(3) << 3;
                // Region 0 spans eighteen pairs at MPEG-1 rates; at the
                // LSF rates a short block's region 0 is the same, a
                // start/stop block's is twenty-seven pairs (fifty-four
                // at 8000 Hz, thirty-six for its short blocks).
                if (g.bt == 2) {
                    g.r1 = rate_idx == 8 ? 36 : 18;
                } else {
                    g.r1 = rate_idx < 3 ? 18 : (rate_idx == 8 ? 54 : 27);
                }
                g.r2 = 288;
            } else {
                for (int k = 0; k < 3; ++k) g.ts[k] = side.read(5);
                const unsigned r0c = side.read(4);
                const unsigned r1c = side.read(3);
                g.r1 = unsigned(kL3LongIdx[rate_idx][r0c + 1] / 2);
                g.r2 = (r0c + 1 + r1c + 1 > 22)
                           ? 288
                           : unsigned(kL3LongIdx[rate_idx][r0c + 1 + r1c + 1] / 2);
                g.bt = 0;
                g.mixed = false;
            }
            if (lsf) {
                g.pre = false;  // the compress value may still raise it
            } else {
                g.pre = side.read(1) != 0;
            }
            g.sss = side.read(1);
            g.c1 = side.read(1);
        }
    }
    if (side.over) {
        error = "a Layer III frame's side information runs past its bytes";
        return false;
    }
    const std::size_t side_bytes = (side.pos + 7) / 8;
    if (side_bytes > payload_len) {
        error = "a Layer III frame holds no main data";
        return false;
    }
    const std::size_t slots = payload_len - side_bytes;
    const std::size_t cum_before = state.reservoir.size();
    {
        MpegBits seg;
        seg.data = payload;
        seg.size = payload_len;
        seg.pos = side.pos;
        for (std::size_t i = 0; i < slots; ++i)
            state.reservoir.push_back(uint8_t(seg.read(8)));
    }
    if (header_frame) return true;
    if (cum_before < mdb) {
        error = "a Layer III frame's main_data_begin reaches before the "
                "bit reservoir";
        return false;
    }
    const bool ms = stereo == 2 && header.mode == 1 && (header.mode_ext & 2);
    const bool isst = stereo == 2 && header.mode == 1 && (header.mode_ext & 1);
    MpegBits br;
    br.data = state.reservoir.data();
    br.size = state.reservoir.size();
    br.pos = (cum_before - mdb) * 8;
    double xrs[2][576];
    for (int grn = 0; grn < ngrn; ++grn) {
        for (unsigned ch = 0; ch < stereo; ++ch) {
            L3GrInfo& g = infos[grn][ch];
            const std::size_t gstart = br.pos;
            l3_read_scalefactors(br, g, state.scf[ch], state.scf_bad[ch],
                                 grn == 1 ? scfsi[ch] : -1,
                                 isst && ch == 1);
            if (!l3_dequantize(br, xrs[ch], state.scf[ch], g,
                               unsigned(rate_idx), ms ? -2 : 0,
                               gstart + g.p23)) {
                error = "a Layer III granule's Huffman data does not read";
                return false;
            }
            br.pos = gstart + g.p23;
            if (br.over) {
                error = "a Layer III granule runs past the bit reservoir";
                return false;
            }
        }
        if (stereo == 2) {
            L3GrInfo& g0 = infos[grn][0];
            L3GrInfo& g1 = infos[grn][1];
            if (ms) {
                const int mx = std::max(g0.maxb, g1.maxb);
                const int n = 18 * mx;
                for (int i = 0; i < n; ++i) {
                    const double t0 = xrs[0][i], t1 = xrs[1][i];
                    xrs[0][i] = t0 + t1;
                    xrs[1][i] = t0 - t1;
                }
            }
            if (isst) {
                for (int i = 0; i < 39; ++i)
                    g1.nois[i] = lsf ? state.scf_bad[1][i]
                                     : state.scf[1][i] == 7;
                l3_i_stereo(xrs[0], xrs[1], state.scf[1], state.scf_bad[1],
                            g1, unsigned(rate_idx), ms);
            }
            if (ms || isst) {
                const int mx = std::max(g0.maxb, g1.maxb);
                g0.maxb = mx;
                g1.maxb = mx;
            }
        }
        for (unsigned ch = 0; ch < stereo; ++ch)
            l3_antialias(xrs[ch], infos[grn][ch]);
        double emit[2][32][18];
        for (unsigned ch = 0; ch < stereo; ++ch) {
            l3_hybrid_add(state, xrs[ch], infos[grn][ch], ch);
            l3_hybrid_emit(state, ch, emit[ch]);
        }
        ++state.granule;
        for (int ss = 0; ss < 18; ++ss) {
            MpegGranule granule;
            for (int sb = 0; sb < 32; ++sb) {
                granule.samples[0][sb] = emit[0][sb][ss];
                granule.samples[1][sb] = stereo == 2 ? emit[1][sb][ss] : 0.0;
            }
            granules.push_back(granule);
        }
    }
    return true;
}

/// Reads the stream's first frame for a Xing/Info header frame and the
/// LAME/Lavf encoder tag behind it: the header frame contributes only
/// reservoir bytes (no samples), and the tag's encoder delay and
/// padding say how many samples at each end are priming and stuffing.
struct L3Gapless {
    bool header_frame = false;
    bool has_tag = false;
    unsigned delay = 0;
    unsigned padding = 0;
};

L3Gapless l3_read_gapless(const uint8_t* data, std::size_t size,
                          std::size_t offset, std::size_t frame_size,
                          const MpegFrameHeader& header) {
    L3Gapless out;
    const std::size_t side_bytes =
        header.lsf ? (header.stereo == 2 ? 17 : 9)
                   : (header.stereo == 2 ? 32 : 17);
    const std::size_t base = offset + 4 + (header.crc ? 2 : 0) + side_bytes;
    const std::size_t frame_end = offset + frame_size;
    if (base + 8 > frame_end || base + 8 > size) return out;
    if (std::memcmp(data + base, "Xing", 4) != 0 &&
        std::memcmp(data + base, "Info", 4) != 0)
        return out;
    out.header_frame = true;
    const uint32_t flags = (uint32_t(data[base + 4]) << 24) |
                           (uint32_t(data[base + 5]) << 16) |
                           (uint32_t(data[base + 6]) << 8) |
                           uint32_t(data[base + 7]);
    std::size_t p = base + 8;
    if (flags & 0x01) p += 4;
    if (flags & 0x02) p += 4;
    if (flags & 0x04) p += 100;
    if (flags & 0x08) p += 4;
    if (p + 36 > frame_end || p + 36 > size) return out;
    if (std::memcmp(data + p, "LAME", 4) != 0 &&
        std::memcmp(data + p, "Lavf", 4) != 0)
        return out;
    out.has_tag = true;
    out.delay = (unsigned(data[p + 21]) << 4) | (unsigned(data[p + 22]) >> 4);
    out.padding = ((unsigned(data[p + 22]) & 0xF) << 8) | unsigned(data[p + 23]);
    return out;
}
} // namespace

bool decode_mpeg_audio_layers_1_2(const uint8_t* data, std::size_t size,
                                  MpegAudioPcm& out, std::string& error) {
    out = MpegAudioPcm{};
    const auto file = litebird::Mp3Container::parse(data, size);
    if (file.status != litebird::Mp3Container::Status::Ok) {
        out.status = MpegAudioPcm::Status::Malformed;
        error = file.error.empty() ? "the stream's frame walk failed" : file.error;
        return false;
    }
    MpegSynth synth;
    std::vector<MpegGranule> granules;
    L3State l3_state;
    L3Gapless gapless;
    bool l3_used = false;
    bool saw_layer12 = false;
    std::size_t frame_index = 0;
    for (const auto& frame : file.frames) {
        MpegFrameHeader header;
        if (!read_mpeg_frame_header(data, size, frame.offset, header)) {
            out.status = MpegAudioPcm::Status::Malformed;
            error = "a frame's header does not read";
            return false;
        }
        out.layer = header.layer;
        out.sample_rate = header.samplerate_hz;
        out.num_channels = uint16_t(header.stereo);
        bool ok = true;
        if (header.layer == 3) {
            if (saw_layer12) {
                out.status = MpegAudioPcm::Status::Malformed;
                error = "a Layer III frame follows frames of another layer";
                return false;
            }
            l3_used = true;
            bool header_frame = false;
            if (frame_index == 0) {
                gapless = l3_read_gapless(data, size, frame.offset,
                                          frame.size, header);
                header_frame = gapless.header_frame;
            }
            ok = l3_decode_frame(data, frame.offset, frame.size, header,
                                 l3_state, header_frame, granules, error);
        } else {
            if (l3_used) {
                out.status = MpegAudioPcm::Status::Malformed;
                error = "a frame of another layer follows Layer III frames";
                return false;
            }
            saw_layer12 = true;
            ok = header.layer == 1
                     ? decode_mpeg_layer1_frame(data, frame.offset, frame.size,
                                                header, granules, error)
                     : decode_mpeg_layer2_frame(data, frame.offset, frame.size,
                                                header, granules, error);
        }
        if (!ok) {
            out.status = MpegAudioPcm::Status::Malformed;
            return false;
        }
        ++out.mpeg_frames;
        ++frame_index;
    }
    // The granule ring shifts once per granule, in the time order the
    // granules were decoded; the channels split planar.
    const unsigned ch = out.num_channels ? out.num_channels : 1;
    out.channels.assign(ch, {});
    for (auto& granule : granules) {
        synth.offset = (synth.offset - 64) & 0x3FF;
        double pcm[2][32];
        mpeg_synth_block(synth, 0, granule.samples[0], pcm[0]);
        if (ch == 2) mpeg_synth_block(synth, 1, granule.samples[1], pcm[1]);
        for (unsigned j = 0; j < 32; ++j) out.channels[0].push_back(float(pcm[0][j]));
        if (ch == 2)
            for (unsigned j = 0; j < 32; ++j) out.channels[1].push_back(float(pcm[1][j]));
    }
    if (l3_used && gapless.has_tag && !out.channels.empty()) {
        // The tag's delay counts the encoder's priming samples; the
        // synthesis here (the reference filterbank) trails ffmpeg's by
        // 529 samples at the stream's head, so the front trim runs that
        // much deeper and the back trim that much less, never below
        // zero. Measured against ffmpeg's decode of tagged files.
        constexpr std::size_t kPriming = 529;
        const std::size_t total = out.channels[0].size();
        const std::size_t front =
            std::min(total, std::size_t(gapless.delay) + kPriming);
        std::size_t back = gapless.padding > kPriming
                               ? std::size_t(gapless.padding) - kPriming
                               : 0;
        if (back > total - front) back = total - front;
        for (auto& channel : out.channels) {
            channel.erase(channel.begin(),
                          channel.begin() + static_cast<std::ptrdiff_t>(front));
            if (back) channel.resize(channel.size() - back);
        }
    }
    out.num_frames = out.channels.empty() ? 0 : out.channels[0].size();
    out.status = MpegAudioPcm::Status::Ok;
    return true;
}

} // namespace litebird
