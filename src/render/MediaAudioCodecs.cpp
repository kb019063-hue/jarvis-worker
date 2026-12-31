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
    if (file.layer == 3) {
        out.status = MpegAudioPcm::Status::Unsupported;
        out.layer = 3;
        error = "the stream's codec is MPEG audio layer III, whose decoder is "
                "its own piece; layers I and II decode";
        return false;
    }
    MpegSynth synth;
    std::vector<MpegGranule> granules;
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
        const bool ok = header.layer == 1
                            ? decode_mpeg_layer1_frame(data, frame.offset, frame.size,
                                                       header, granules, error)
                            : decode_mpeg_layer2_frame(data, frame.offset, frame.size,
                                                       header, granules, error);
        if (!ok) {
            out.status = MpegAudioPcm::Status::Malformed;
            return false;
        }
        ++out.mpeg_frames;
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
    out.num_frames = out.channels.empty() ? 0 : out.channels[0].size();
    out.status = MpegAudioPcm::Status::Ok;
    return true;
}

} // namespace litebird
