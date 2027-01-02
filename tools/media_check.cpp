#include "litebird/render/JpegDecoder.hpp"
#include "litebird/render/GifDecoder.hpp"
#include "litebird/render/WebPDecoder.hpp"
#include "litebird/render/Vp8Decoder.hpp"
#include "litebird/render/AvifContainer.hpp"
#include "litebird/render/Mp4Container.hpp"
#include "litebird/render/MediaAudioCodecs.hpp"
#include "litebird/render/OggContainer.hpp"
#include "litebird/render/WebmContainer.hpp"
#include "litebird/render/Mp3Container.hpp"
#include "litebird/render/MpegTsContainer.hpp"
#include "litebird/render/MpegPsContainer.hpp"
#include "litebird/render/Av1Decoder.hpp"
#include "litebird/render/ImageDecoder.hpp"
#include "litebird/render/SvgRenderer.hpp"
#include "litebird/html/HtmlParser.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

bool read_file_bytes(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return false;
    ifs.seekg(0, std::ios::end);
    const std::streamoff sz = ifs.tellg();
    if (sz < 0) return false;
    ifs.seekg(0, std::ios::beg);
    out.resize(static_cast<size_t>(sz));
    if (sz > 0) {
        ifs.read(reinterpret_cast<char*>(out.data()), sz);
    }
    return ifs.good() || ifs.eof();
}

bool write_ppm(const std::string& path, const litebird::ImageData& img) {
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) return false;
    ofs << "P6\n" << img.width << " " << img.height << "\n255\n";
    std::vector<uint8_t> rgb(static_cast<size_t>(img.width) * static_cast<size_t>(img.height) * 3u);
    for (size_t i = 0; i < img.pixels.size(); ++i) {
        const auto c = litebird::Color::from_argb(img.pixels[i]);
        rgb[i * 3 + 0] = c.r;
        rgb[i * 3 + 1] = c.g;
        rgb[i * 3 + 2] = c.b;
    }
    ofs.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
    return ofs.good();
}

bool write_rgba(const std::string& path, const litebird::ImageData& img) {
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) return false;
    std::vector<uint8_t> rgba(static_cast<size_t>(img.width) * static_cast<size_t>(img.height) * 4u);
    for (size_t i = 0; i < img.pixels.size(); ++i) {
        const auto c = litebird::Color::from_argb(img.pixels[i]);
        rgba[i * 4 + 0] = c.r;
        rgba[i * 4 + 1] = c.g;
        rgba[i * 4 + 2] = c.b;
        rgba[i * 4 + 3] = c.a;
    }
    ofs.write(reinterpret_cast<const char*>(rgba.data()), static_cast<std::streamsize>(rgba.size()));
    return ofs.good();
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: media_check <--decode-jpeg|--decode-gif|--decode-webp|--decode-webp-anim|--decode-vp8|"
                     "--probe-avif|--probe-media|--decode-avif|--render-svg|"
                     "--fuzz-jpeg|--fuzz-gif|--fuzz-webp|--fuzz-vp8|--fuzz-avif|--fuzz-svg> <in> [out]\n";
        return 2;
    }
    const std::string mode = argv[1];

    if (mode == "--fuzz-batch") {
        // Usage: media_check --fuzz-batch <jpeg|gif|webp|vp8|avif|mp4|ogg|webm|mp3|ts|svg> <file1> [file2 ...]
        if (argc < 4) return 2;
        const std::string kind = argv[2];
        for (int i = 3; i < argc; ++i) {
            std::vector<uint8_t> b;
            if (!read_file_bytes(argv[i], b)) continue;
            if (kind == "jpeg") {
                (void)litebird::JpegDecoder::decode_detailed(b.data(), b.size());
            } else if (kind == "gif") {
                (void)litebird::GifDecoder::decode_frames(b.data(), b.size(), 16);
            } else if (kind == "webp") {
                (void)litebird::WebPDecoder::decode_detailed(b.data(), b.size());
                (void)litebird::WebPDecoder::decode_frames(b.data(), b.size(), 16);
            } else if (kind == "vp8") {
                litebird::Vp8Decoder::Frame frame;
                std::string error;
                if (litebird::Vp8Decoder::decode(b.data(), b.size(), frame, error) ==
                    litebird::Vp8Decoder::Status::Ok) {
                    std::vector<uint32_t> pixels;
                    litebird::Vp8Decoder::to_argb(frame, nullptr, 0, pixels);
                }
            } else if (kind == "avif") {
                const auto file = litebird::AvifContainer::parse(b.data(), b.size());
                if (file.status == litebird::AvifContainer::Status::Ok) {
                    litebird::Av1Decoder::Stream av1;
                    std::string error;
                    (void)litebird::Av1Decoder::inspect(file.primary, av1, error);
                }
                (void)litebird::ImageDecoder::decode_bytes(b.data(), b.size(), "image/avif");
            } else if (kind == "mp4") {
                const auto file = litebird::Mp4Container::parse(b.data(), b.size());
                if (file.audio_track() != nullptr) {
                    litebird::WavAudio wav;
                    std::string error;
                    (void)litebird::Mp4Container::decode_pcm_track(*file.audio_track(),
                                                                   b.data(), b.size(), wav, error);
                }
            } else if (kind == "ogg") {
                (void)litebird::OggContainer::parse(b.data(), b.size());
            } else if (kind == "webm") {
                (void)litebird::WebmContainer::parse(b.data(), b.size());
            } else if (kind == "mp3") {
                (void)litebird::Mp3Container::parse(b.data(), b.size());
            } else if (kind == "ts") {
                (void)litebird::MpegTsContainer::parse(b.data(), b.size());
            } else if (kind == "ps") {
                (void)litebird::MpegPsContainer::parse(b.data(), b.size());
            } else if (kind == "svg") {
                std::string markup(reinterpret_cast<const char*>(b.data()), b.size());
                auto doc = litebird::HtmlParser::parse(markup);
                auto svgs = doc->get_elements_by_tag_name("svg");
                if (!svgs.empty()) {
                    (void)litebird::SvgRenderer::render(svgs[0], 64.0f, 64.0f);
                }
            } else {
                return 2;
            }
        }
        return 0;
    }

    const std::string in_path = argv[2];
    std::vector<uint8_t> bytes;
    if (!read_file_bytes(in_path, bytes)) {
        std::cerr << "Failed to read " << in_path << "\n";
        return 2;
    }

    if (mode == "--decode-jpeg") {
        if (argc < 4) return 2;
        auto res = litebird::JpegDecoder::decode_detailed(bytes.data(), bytes.size());
        if (!res.ok()) {
            std::cerr << "JPEG error: " << res.error << "\n";
            return 1;
        }
        if (!write_ppm(argv[3], *res.image)) {
            std::cerr << "Failed to write PPM\n";
            return 2;
        }
        std::cout << res.width << " " << res.height << " " << res.components << " "
                  << (res.progressive ? "progressive" : "sequential") << "\n";
        return 0;
    }

    if (mode == "--decode-gif") {
        if (argc < 4) return 2;
        auto res = litebird::GifDecoder::decode_frames(bytes.data(), bytes.size());
        if (!res.ok()) {
            std::cerr << "GIF error: " << res.error << "\n";
            return 1;
        }
        const std::string prefix = argv[3];
        std::cout << res.width << " " << res.height << " " << res.frames.size() << " " << res.loop_count << "\n";
        for (size_t i = 0; i < res.frames.size(); ++i) {
            const std::string out_file = prefix + "_" + std::to_string(i) + ".rgba";
            if (!write_rgba(out_file, *res.frames[i].image)) return 2;
            std::cout << res.frames[i].delay_ms << " " << static_cast<int>(res.frames[i].disposal) << "\n";
        }
        return 0;
    }

    if (mode == "--decode-webp") {
        if (argc < 4) return 2;
        auto res = litebird::WebPDecoder::decode_detailed(bytes.data(), bytes.size());
        if (!res.ok()) {
            std::cerr << "WebP error (" << litebird::WebPDecoder::status_string(res.status) << "): " << res.error << "\n";
            return 1;
        }
        if (!write_ppm(argv[3], *res.image)) {
            std::cerr << "Failed to write PPM\n";
            return 2;
        }
        // PPM carries no alpha, and a lossless WebP keeps the colour of fully
        // transparent pixels, so the caller may ask for RGBA as well.
        if (argc >= 5 && !write_rgba(argv[4], *res.image)) {
            std::cerr << "Failed to write RGBA\n";
            return 2;
        }
        std::cout << res.image->width << " " << res.image->height
                  << (res.lossy ? " lossy\n" : " lossless\n");
        return 0;
    }

    if (mode == "--decode-webp-anim") {
        // Every frame of an animation, composited on the canvas, one `.rgba`
        // per frame: `<prefix>_<n>.rgba`. The first line is the canvas size,
        // the frame count, the loop count, the background colour and whether
        // the file is an animation at all or a still image asked for its
        // frames; then one line per frame with its geometry and its methods.
        if (argc < 4) return 2;
        const size_t max_frames = argc >= 5 ? static_cast<size_t>(std::strtoul(argv[4], nullptr, 10))
                                           : litebird::WebPDecoder::kMaxFrames;
        auto anim = litebird::WebPDecoder::decode_frames(bytes.data(), bytes.size(), max_frames);
        if (!anim.ok()) {
            std::cerr << "WebP animation error: " << anim.error << "\n";
            return 1;
        }
        const std::string prefix = argv[3];
        char background[16];
        std::snprintf(background, sizeof(background), "%08x", anim.background);
        std::cout << anim.canvas_width << " " << anim.canvas_height << " " << anim.frames.size() << " "
                  << anim.loop_count << " " << background << " " << (anim.animated ? "animated" : "still")
                  << "\n";
        for (size_t i = 0; i < anim.frames.size(); ++i) {
            const auto& frame = anim.frames[i];
            const std::string out_file = prefix + "_" + std::to_string(i) + ".rgba";
            if (!write_rgba(out_file, *frame.image)) return 2;
            std::cout << frame.duration_ms << " " << frame.x << " " << frame.y << " " << frame.width << " "
                      << frame.height << " " << (frame.blend ? "blend" : "noblend") << " "
                      << (frame.dispose_to_background ? "dispose" : "keep") << "\n";
        }
        return 0;
    }

    if (mode == "--decode-vp8") {
        // The bytes a `VP8 ` chunk carries: the frame tag and everything after
        // it, with no RIFF around it.
        if (argc < 4) return 2;
        litebird::Vp8Decoder::Frame frame;
        std::string error;
        const auto status = litebird::Vp8Decoder::decode(bytes.data(), bytes.size(), frame, error);
        if (status != litebird::Vp8Decoder::Status::Ok) {
            std::cerr << "VP8 error (" << litebird::Vp8Decoder::status_string(status) << "): " << error << "\n";
            return 1;
        }
        std::vector<uint32_t> pixels;
        litebird::Vp8Decoder::to_argb(frame, nullptr, 0, pixels);
        litebird::ImageData image;
        image.width = frame.width;
        image.height = frame.height;
        image.pixels = std::move(pixels);
        if (!write_ppm(argv[3], image)) {
            std::cerr << "Failed to write PPM\n";
            return 2;
        }
        if (argc >= 5 && !write_rgba(argv[4], image)) {
            std::cerr << "Failed to write RGBA\n";
            return 2;
        }
        std::cout << image.width << " " << image.height << "\n";
        return 0;
    }

    if (mode == "--fuzz-vp8") {
        litebird::Vp8Decoder::Frame frame;
        std::string error;
        if (litebird::Vp8Decoder::decode(bytes.data(), bytes.size(), frame, error) ==
            litebird::Vp8Decoder::Status::Ok) {
            std::vector<uint32_t> pixels;
            litebird::Vp8Decoder::to_argb(frame, nullptr, 0, pixels);
        }
        return 0;
    }

    if (mode == "--probe-webp") {
        const auto status = litebird::WebPDecoder::probe(bytes.data(), bytes.size());
        std::cout << litebird::WebPDecoder::status_string(status) << "\n";
        return status == litebird::WebPDecoder::Status::Ok ? 0 : 1;
    }

    if (mode == "--fuzz-webp") {
        (void)litebird::WebPDecoder::decode_detailed(bytes.data(), bytes.size());
        (void)litebird::WebPDecoder::decode_frames(bytes.data(), bytes.size(), 16);
        return 0;
    }

    if (mode == "--probe-avif") {
        const bool is_avif = litebird::AvifContainer::is_avif(bytes.data(), bytes.size());
        const auto file = litebird::AvifContainer::parse(bytes.data(), bytes.size());
        const char* status_name = "Unknown";
        switch (file.status) {
            case litebird::AvifContainer::Status::Ok: status_name = "Ok"; break;
            case litebird::AvifContainer::Status::NotAvif: status_name = "NotAvif"; break;
            case litebird::AvifContainer::Status::Malformed: status_name = "Malformed"; break;
            case litebird::AvifContainer::Status::Unsupported: status_name = "Unsupported"; break;
        }
        std::cout << "status=" << status_name << "\n";
        std::cout << "is_avif=" << (is_avif ? 1 : 0) << "\n";
        std::cout << "major_brand=" << file.major_brand << "\n";
        std::cout << "primary_id=" << file.primary_id << "\n";
        std::cout << "items=" << file.items.size() << "\n";
        if (file.status == litebird::AvifContainer::Status::Ok) {
            const auto& p = file.primary;
            std::cout << "type=" << p.type << "\n";
            std::cout << "ispe=" << (p.has_ispe ? 1 : 0) << " " << p.width << " " << p.height << "\n";
            std::cout << "pixi=" << (p.has_pixi ? 1 : 0);
            if (p.has_pixi) {
                std::cout << " ";
                for (size_t i = 0; i < p.bit_depth.size(); ++i) {
                    if (i > 0) std::cout << ",";
                    std::cout << static_cast<unsigned>(p.bit_depth[i]);
                }
            }
            std::cout << "\n";
            std::cout << "av1c=" << (p.has_av1c ? 1 : 0)
                      << " profile=" << static_cast<unsigned>(p.av1c.seq_profile)
                      << " level=" << static_cast<unsigned>(p.av1c.seq_level_idx_0)
                      << " high_bd=" << (p.av1c.high_bitdepth ? 1 : 0)
                      << " twelve_bit=" << (p.av1c.twelve_bit ? 1 : 0)
                      << " mono=" << (p.av1c.monochrome ? 1 : 0)
                      << " sub_x=" << (p.av1c.subsampling_x ? 1 : 0)
                      << " sub_y=" << (p.av1c.subsampling_y ? 1 : 0)
                      << " csp=" << static_cast<unsigned>(p.av1c.chroma_sample_position)
                      << "\n";
            std::cout << "colr=" << (p.colour.present ? 1 : 0)
                      << " nclx=" << (p.colour.is_nclx ? 1 : 0)
                      << " " << p.colour.primaries
                      << " " << p.colour.transfer
                      << " " << p.colour.matrix
                      << " " << (p.colour.full_range ? 1 : 0) << "\n";
            std::cout << "payload_bytes=" << p.payload.size() << "\n";
            std::cout << "alpha_id=" << file.alpha_id << "\n";
            if (file.alpha_id != 0) {
                for (const auto& it : file.items) {
                    if (it.id != file.alpha_id) continue;
                    std::cout << "alpha_aux_type=" << it.aux_type << "\n";
                    std::cout << "alpha_ispe=" << (it.has_ispe ? 1 : 0) << " "
                              << it.width << " " << it.height << "\n";
                    std::cout << "alpha_payload_bytes=" << it.payload.size() << "\n";
                }
            }
            litebird::Av1Decoder::Stream av1;
            std::string av1_error;
            const auto av1_status = litebird::Av1Decoder::inspect(p, av1, av1_error);
            std::cout << "av1_status=" << litebird::Av1Decoder::status_string(av1_status) << "\n";
            std::cout << "av1_obus=" << av1.obus.size() << "\n";
            std::cout << "av1_coded_frame=" << (av1.has_coded_frame ? 1 : 0) << "\n";
            std::cout << "av1_frame_obus=" << av1.frame_obu_count << "\n";
            std::cout << "av1_seq_profile=" << static_cast<unsigned>(av1.sequence.seq_profile) << "\n";
            std::cout << "av1_seq_level=" << static_cast<unsigned>(av1.sequence.seq_level_idx_0) << "\n";
            std::cout << "av1_still_picture=" << (av1.sequence.still_picture ? 1 : 0) << "\n";
            std::cout << "av1_reduced_still=" << (av1.sequence.reduced_still_picture_header ? 1 : 0) << "\n";
            std::cout << "av1_max_frame=" << av1.sequence.max_frame_width << " "
                      << av1.sequence.max_frame_height << "\n";
            std::cout << "av1_frame_size=" << av1.frame.upscaled_width << " "
                      << av1.frame.frame_height << "\n";
            std::cout << "av1_coded_frame_size=" << av1.frame.frame_width << " "
                      << av1.frame.frame_height << "\n";
            std::cout << "av1_render_size=" << av1.frame.render_width << " "
                      << av1.frame.render_height << "\n";
            std::cout << "av1_frame_header_bits=" << av1.frame.header_bits << "\n";
            std::cout << "av1_frame_header_bytes=" << av1.frame.header_bytes << "\n";
            std::cout << "av1_superres=" << (av1.frame.use_superres ? 1 : 0) << "\n";
            std::cout << "av1_screen_content_tools="
                      << (av1.frame.allow_screen_content_tools ? 1 : 0) << "\n";
            std::cout << "av1_allow_intrabc=" << (av1.frame.allow_intrabc ? 1 : 0) << "\n";
            std::cout << "av1_coded_lossless=" << (av1.frame.coded_lossless ? 1 : 0) << "\n";
            std::cout << "av1_all_lossless=" << (av1.frame.all_lossless ? 1 : 0) << "\n";
            std::cout << "av1_tile_grid=" << av1.frame.tile_cols << " "
                      << av1.frame.tile_rows << "\n";
            std::cout << "av1_tile_groups=" << av1.frame.tile_group_count << "\n";
            std::cout << "av1_tiles=" << av1.tiles.size() << "\n";
            std::cout << "av1_tile_data_bytes=" << av1.frame.tile_data_bytes << "\n";
            std::cout << "av1_bit_depth=" << static_cast<unsigned>(av1.sequence.bit_depth) << "\n";
            std::cout << "av1_mono=" << (av1.sequence.monochrome ? 1 : 0) << "\n";
            std::cout << "av1_subsampling=" << (av1.sequence.subsampling_x ? 1 : 0) << " "
                      << (av1.sequence.subsampling_y ? 1 : 0) << "\n";
            std::cout << "av1_csp=" << static_cast<unsigned>(av1.sequence.chroma_sample_position) << "\n";
            std::cout << "av1_range=" << (av1.sequence.full_range ? 1 : 0) << "\n";
            if (argc >= 4) {
                std::ofstream ofs(argv[3], std::ios::binary);
                if (!ofs) {
                    std::cerr << "Failed to write AV1 payload\n";
                    return 2;
                }
                if (!p.payload.empty()) {
                    ofs.write(reinterpret_cast<const char*>(p.payload.data()),
                              static_cast<std::streamsize>(p.payload.size()));
                }
                if (!ofs.good()) return 2;
            }
            return 0;
        }
        std::cout << "error=" << file.error << "\n";
        return 1;
    }

    if (mode == "--probe-media") {
        // The media container layer: what MP4 and Ogg answer before any
        // codec is asked to decode. With an output path, a decodable PCM
        // track is decoded to planar float32 little-endian raw (channel
        // major, the WavAudio layout).
        const char* status_name = "Unknown";
        auto status_line = [&status_name](const char* s) { status_name = s; };
        const bool want_pcm_out = argc >= 4;
        std::ofstream pcm_out;
        if (want_pcm_out) pcm_out.open(argv[3], std::ios::binary);
        if (litebird::Mp4Container::looks_like_mp4(bytes.data(), bytes.size())) {
            const auto file = litebird::Mp4Container::parse(bytes.data(), bytes.size());
            switch (file.status) {
                case litebird::Mp4Container::Status::Ok: status_line("Ok"); break;
                case litebird::Mp4Container::Status::NotMp4: status_line("NotMp4"); break;
                case litebird::Mp4Container::Status::Malformed: status_line("Malformed"); break;
                case litebird::Mp4Container::Status::Unsupported: status_line("Unsupported"); break;
            }
            std::cout << "container=mp4\n";
            std::cout << "status=" << status_name << "\n";
            std::cout << "brand=" << file.major_brand << "\n";
            std::cout << "movie_timescale=" << file.timescale << "\n";
            std::cout << "movie_duration=" << file.duration_in_timescale << "\n";
            std::cout << "tracks=" << file.tracks.size() << "\n";
            std::cout << "reason=" << file.error << "\n";
            for (std::size_t i = 0; i < file.tracks.size(); ++i) {
                const auto& t = file.tracks[i];
                const char* kind = t.is_audio ? "soun" : (t.is_video ? "vide" : t.handler_type.c_str());
                std::cout << "track" << i << "_id=" << t.track_id << "\n";
                std::cout << "track" << i << "_kind=" << kind << "\n";
                std::cout << "track" << i << "_codec=" << t.codec_fourcc << "\n";
                std::cout << "track" << i << "_timescale=" << t.timescale << "\n";
                std::cout << "track" << i << "_duration=" << t.duration_in_timescale << "\n";
                std::cout << "track" << i << "_samples=" << t.samples.size() << "\n";
                std::cout << "track" << i << "_channels=" << t.num_channels << "\n";
                std::cout << "track" << i << "_bits=" << t.bits_per_sample << "\n";
                std::cout << "track" << i << "_rate=" << t.sample_rate << "\n";
                std::cout << "track" << i << "_pcm=" << (t.is_pcm() ? 1 : 0) << "\n";
            }
            const auto* audio = file.audio_track();
            if (audio != nullptr) {
                litebird::WavAudio wav;
                std::string err;
                if (litebird::Mp4Container::decode_pcm_track(*audio, bytes.data(), bytes.size(), wav, err)) {
                    std::cout << "pcm_frames=" << wav.num_frames << "\n";
                    std::cout << "pcm_channels=" << wav.num_channels << "\n";
                    std::cout << "pcm_rate=" << wav.sample_rate << "\n";
                    std::cout << "pcm_duration=" << wav.duration_seconds << "\n";
                    if (want_pcm_out && pcm_out.is_open()) {
                        for (const auto& ch : wav.channels) {
                            for (const float v : ch) {
                                const float le = v;
                                const char* p = reinterpret_cast<const char*>(&le);
                                pcm_out.write(p, 4);
                            }
                        }
                        std::cout << "pcm_written=" << 1 << "\n";
                    } else {
                        std::cout << "pcm_written=" << 0 << "\n";
                        std::cout << "pcm_refused="
                                  << (want_pcm_out ? "cannot open the output path" : "no output path was given")
                                  << "\n";
                    }
                } else {
                    std::cout << "pcm_written=" << 0 << "\n";
                    std::cout << "pcm_refused=" << err << "\n";
                }
            }
            return 0;
        }
        if (litebird::OggContainer::looks_like_ogg(bytes.data(), bytes.size())) {
            const auto file = litebird::OggContainer::parse(bytes.data(), bytes.size());
            switch (file.status) {
                case litebird::OggContainer::Status::Ok: status_line("Ok"); break;
                case litebird::OggContainer::Status::NotOgg: status_line("NotOgg"); break;
                case litebird::OggContainer::Status::Malformed: status_line("Malformed"); break;
                case litebird::OggContainer::Status::Unsupported: status_line("Unsupported"); break;
            }
            std::cout << "container=ogg\n";
            std::cout << "status=" << status_name << "\n";
            std::cout << "pages=" << file.page_count << "\n";
            std::cout << "streams=" << file.streams.size() << "\n";
            std::cout << "reason=" << file.error << "\n";
            for (std::size_t i = 0; i < file.streams.size(); ++i) {
                const auto& s = file.streams[i];
                std::cout << "stream" << i << "_serial=" << s.serial << "\n";
                std::cout << "stream" << i << "_codec=" << s.codec << "\n";
                std::cout << "stream" << i << "_pages=" << s.pages.size() << "\n";
                std::cout << "stream" << i << "_last_granule=" << s.last_granule << "\n";
                std::cout << "stream" << i << "_first_packet=" << s.first_packet.size() << "\n";
            }
            return 0;
        }
    if (litebird::WebmContainer::looks_like_webm(bytes.data(), bytes.size())) {
        const auto file = litebird::WebmContainer::parse(bytes.data(), bytes.size());
        const char* status_name = "Unknown";
        switch (file.status) {
            case litebird::WebmContainer::Status::Ok: status_name = "Ok"; break;
            case litebird::WebmContainer::Status::NotWebm: status_name = "NotWebm"; break;
            case litebird::WebmContainer::Status::Malformed: status_name = "Malformed"; break;
            case litebird::WebmContainer::Status::Unsupported: status_name = "Unsupported"; break;
        }
        std::cout << "container=webm\n";
        std::cout << "status=" << status_name << "\n";
        std::cout << "doc_type=" << file.doc_type << "\n";
        std::cout << "doc_type_version=" << file.doc_type_version << "\n";
        std::cout << "timecode_scale=" << file.timecode_scale_ns << "\n";
        std::cout << "duration_ns=" << file.duration_ns << "\n";
        std::cout << "tracks=" << file.tracks.size() << "\n";
        std::cout << "reason=" << file.error << "\n";
        for (std::size_t i = 0; i < file.tracks.size(); ++i) {
            const auto& t = file.tracks[i];
            std::cout << "track" << i << "_number=" << t.number << "\n";
            std::cout << "track" << i << "_kind=" << (t.is_audio ? "soun" : (t.is_video ? "vide" : "other")) << "\n";
            std::cout << "track" << i << "_codec=" << t.codec_id << "\n";
            std::cout << "track" << i << "_rate=" << t.sampling_frequency << "\n";
            std::cout << "track" << i << "_channels=" << t.channels << "\n";
            std::cout << "track" << i << "_width=" << t.pixel_width << "\n";
            std::cout << "track" << i << "_height=" << t.pixel_height << "\n";
            std::cout << "track" << i << "_frames=" << t.frame_count << "\n";
        }
        std::cout << "frames=" << file.frames.size() << "\n";
        for (std::size_t i = 0; i < file.frames.size() && i < 4; ++i) {
            const auto& f = file.frames[i];
            std::cout << "frame" << i << "_track=" << f.track_number << "\n";
            std::cout << "frame" << i << "_timestamp=" << f.timestamp_ns << "\n";
            std::cout << "frame" << i << "_offset=" << f.offset << "\n";
            std::cout << "frame" << i << "_size=" << f.size << "\n";
            std::cout << "frame" << i << "_keyframe=" << (f.keyframe ? 1 : 0) << "\n";
        }
        // WebM carries no plain PCM, so the decode is refused with the
        // codec's name: the same honest refusal the other containers give.
        for (const auto& t : file.tracks) {
            if (t.is_audio) {
                std::cout << "pcm_written=" << 0 << "\n";
                std::cout << "pcm_refused=the track's codec is '" << t.codec_id
                          << "', which is a compressed codec, and no compressed codec is read here\n";
                break;
            }
        }
        return 0;
    }

    if (litebird::MpegTsContainer::looks_like_mpegts(bytes.data(), bytes.size())) {
        const auto file = litebird::MpegTsContainer::parse(bytes.data(), bytes.size());
        const char* ts_status = "Unknown";
        switch (file.status) {
            case litebird::MpegTsContainer::Status::Ok: ts_status = "Ok"; break;
            case litebird::MpegTsContainer::Status::NotMpegTs: ts_status = "NotMpegTs"; break;
            case litebird::MpegTsContainer::Status::Malformed: ts_status = "Malformed"; break;
            case litebird::MpegTsContainer::Status::Unsupported: ts_status = "Unsupported"; break;
        }
        std::cout << "container=mpegts\n";
        std::cout << "status=" << ts_status << "\n";
        std::cout << "packets=" << file.packet_count << "\n";
        std::cout << "programmes=" << file.programmes.size() << "\n";
        for (std::size_t p = 0; p < file.programmes.size() && p < 4; ++p) {
            const auto& prog = file.programmes[p];
            std::cout << "program" << p << "_number=" << prog.program_number << "\n";
            std::cout << "program" << p << "_pmt_pid=" << prog.pmt_pid << "\n";
            std::cout << "program" << p << "_pcr_pid=" << prog.pcr_pid << "\n";
            std::cout << "program" << p << "_tracks=" << prog.tracks.size() << "\n";
            for (std::size_t t = 0; t < prog.tracks.size() && t < 4; ++t) {
                const auto& track = prog.tracks[t];
                std::cout << "track" << t << "_pid=" << track.pid << "\n";
                std::cout << "track" << t << "_stream_type=" << unsigned(track.stream_type) << "\n";
                std::cout << "track" << t << "_codec=" << track.codec_name << "\n";
                std::cout << "track" << t << "_kind="
                          << (track.kind == litebird::MpegTsContainer::TrackKind::Audio ? "audio"
                              : track.kind == litebird::MpegTsContainer::TrackKind::Video ? "video"
                                                                                          : "data")
                          << "\n";
                std::cout << "track" << t << "_samples=" << track.samples.size() << "\n";
                if (!track.samples.empty()) {
                    std::cout << "track" << t << "_sample0_offset=" << track.samples[0].offset << "\n";
                    std::cout << "track" << t << "_sample0_pes_size=" << track.samples[0].pes_size << "\n";
                    std::cout << "track" << t << "_sample0_payload_size=" << track.samples[0].payload_size << "\n";
                    std::cout << "track" << t << "_sample0_has_pts="
                              << (track.samples[0].has_pts ? 1 : 0) << "\n";
                    if (track.samples[0].has_pts)
                        std::cout << "track" << t << "_sample0_pts=" << track.samples[0].pts << "\n";
                    if (track.samples[0].has_dts)
                        std::cout << "track" << t << "_sample0_dts=" << track.samples[0].dts << "\n";
                    std::cout << "track" << t << "_sampleN_pts="
                              << (track.samples.back().has_pts ? 1 : 0) << "\n";
                    if (track.samples.back().has_pts)
                        std::cout << "track" << t << "_sampleN_pts_value=" << track.samples.back().pts << "\n";
                }
            }
        }
        std::cout << "reason=" << file.error << "\n";
        // Every codec a TS carries is a compressed codec: refused, by name.
        const char* first_codec = nullptr;
        for (const auto& prog : file.programmes)
            for (const auto& track : prog.tracks)
                if (!track.samples.empty() && first_codec == nullptr) first_codec = track.codec_name.c_str();
        if (first_codec != nullptr && file.status == litebird::MpegTsContainer::Status::Ok) {
            std::cout << "pcm_written=" << 0 << "\n";
            std::cout << "pcm_refused=the track's codec is '" << first_codec
                      << "', which is a compressed codec, and no compressed codec is read here\n";
        }
        return 0;
    }

    if (litebird::MpegPsContainer::looks_like_mpegps(bytes.data(), bytes.size())) {
        const auto file = litebird::MpegPsContainer::parse(bytes.data(), bytes.size());
        const char* ps_status = "Unknown";
        switch (file.status) {
            case litebird::MpegPsContainer::Status::Ok: ps_status = "Ok"; break;
            case litebird::MpegPsContainer::Status::NotMpegPs: ps_status = "NotMpegPs"; break;
            case litebird::MpegPsContainer::Status::Malformed: ps_status = "Malformed"; break;
            case litebird::MpegPsContainer::Status::Unsupported: ps_status = "Unsupported"; break;
        }
        std::cout << "container=mpegps\n";
        std::cout << "status=" << ps_status << "\n";
        std::cout << "packs=" << file.pack_count << "\n";
        std::cout << "packs_mpeg1=" << file.pack_count_mpeg1 << "\n";
        std::cout << "packs_mpeg2=" << file.pack_count_mpeg2 << "\n";
        std::cout << "mux_rate=" << file.mux_rate << "\n";
        std::cout << "first_scr=" << file.first_scr << "\n";
        std::cout << "last_scr=" << file.last_scr << "\n";
        std::cout << "system_headers=" << file.system_header_count << "\n";
        std::cout << "rate_bound=" << file.system_rate_bound << "\n";
        std::cout << "audio_bound=" << file.audio_bound << "\n";
        std::cout << "video_bound=" << file.video_bound << "\n";
        std::cout << "padding_bytes=" << file.padding_bytes << "\n";
        std::cout << "has_psm=" << (file.has_psm ? 1 : 0) << "\n";
        std::cout << "psm_version=" << file.psm_version << "\n";
        std::cout << "tracks=" << file.tracks.size() << "\n";
        for (std::size_t t = 0; t < file.tracks.size() && t < 4; ++t) {
            const auto& track = file.tracks[t];
            std::cout << "track" << t << "_stream_id=" << unsigned(track.stream_id) << "\n";
            std::cout << "track" << t << "_kind="
                      << (track.kind == litebird::MpegPsContainer::TrackKind::Audio ? "audio"
                          : track.kind == litebird::MpegPsContainer::TrackKind::Video ? "video"
                                                                                      : "data")
                      << "\n";
            std::cout << "track" << t << "_codec=" << track.codec_name << "\n";
            std::cout << "track" << t << "_samples=" << track.samples.size() << "\n";
            std::cout << "track" << t << "_buffer_bound=" << (track.has_buffer_bound ? 1 : 0) << "\n";
            if (track.has_buffer_bound) {
                std::cout << "track" << t << "_buffer_scale=" << track.buffer_bound_scale << "\n";
                std::cout << "track" << t << "_buffer_size=" << track.buffer_size_bound << "\n";
            }
            if (!track.samples.empty()) {
                std::cout << "track" << t << "_sample0_offset=" << track.samples[0].offset << "\n";
                std::cout << "track" << t << "_sample0_pes_size=" << track.samples[0].pes_size << "\n";
                std::cout << "track" << t << "_sample0_payload_size=" << track.samples[0].payload_size << "\n";
                std::cout << "track" << t << "_sample0_unbounded=" << (track.samples[0].unbounded ? 1 : 0) << "\n";
                std::cout << "track" << t << "_sample0_has_pts="
                          << (track.samples[0].has_pts ? 1 : 0) << "\n";
                if (track.samples[0].has_pts)
                    std::cout << "track" << t << "_sample0_pts=" << track.samples[0].pts << "\n";
                std::cout << "track" << t << "_sample0_has_dts="
                          << (track.samples[0].has_dts ? 1 : 0) << "\n";
                if (track.samples[0].has_dts)
                    std::cout << "track" << t << "_sample0_dts=" << track.samples[0].dts << "\n";
                std::cout << "track" << t << "_sampleN_pts="
                          << (track.samples.back().has_pts ? 1 : 0) << "\n";
                if (track.samples.back().has_pts)
                    std::cout << "track" << t << "_sampleN_pts_value=" << track.samples.back().pts << "\n";
            }
        }
        std::cout << "reason=" << file.error << "\n";
        // Every codec a PS carries is a compressed codec: refused, by name.
        const char* first_codec = nullptr;
        for (const auto& track : file.tracks)
            if (!track.samples.empty() && first_codec == nullptr) first_codec = track.codec_name.c_str();
        if (first_codec != nullptr && file.status == litebird::MpegPsContainer::Status::Ok) {
            std::cout << "pcm_written=" << 0 << "\n";
            std::cout << "pcm_refused=the track's codec is '" << first_codec
                      << "', which is a compressed codec, and no compressed codec is read here\n";
        }
        return 0;
    }

    if (litebird::Mp3Container::looks_like_mp3(bytes.data(), bytes.size())) {
        const auto file = litebird::Mp3Container::parse(bytes.data(), bytes.size());
        const char* status_name = "Unknown";
        switch (file.status) {
            case litebird::Mp3Container::Status::Ok: status_name = "Ok"; break;
            case litebird::Mp3Container::Status::NotMp3: status_name = "NotMp3"; break;
            case litebird::Mp3Container::Status::Malformed: status_name = "Malformed"; break;
            case litebird::Mp3Container::Status::Unsupported: status_name = "Unsupported"; break;
        }
        std::cout << "container=mp3\n";
        std::cout << "status=" << status_name << "\n";
        std::cout << "id3_size=" << file.id3_size << "\n";
        std::cout << "id3_version=" << file.id3_version << "\n";
        std::cout << "version=" << file.version_name << "\n";
        std::cout << "layer=" << file.layer << "\n";
        std::cout << "bitrate=" << file.bitrate_kbps << "\n";
        std::cout << "rate=" << file.sample_rate << "\n";
        std::cout << "channels=" << file.num_channels << "\n";
        std::cout << "mode=" << file.channel_mode << "\n";
        std::cout << "samples_per_frame=" << file.samples_per_frame << "\n";
        std::cout << "frames=" << file.frames.size() << "\n";
        std::cout << "duration_ns=" << file.duration_ns << "\n";
        std::cout << "xing_frames=" << file.xing_frames << "\n";
        std::cout << "xing_bytes=" << file.xing_bytes << "\n";
        std::cout << "vbri_frames=" << file.vbri_frames << "\n";
        std::cout << "reason=" << file.error << "\n";
        if (!file.frames.empty()) {
            std::cout << "frame0_offset=" << file.frames[0].offset << "\n";
            std::cout << "frame0_size=" << file.frames[0].size << "\n";
            if (file.frames.size() >= 2) {
                std::cout << "frame1_size=" << file.frames[1].size << "\n";
                std::cout << "frame1_sample=" << file.frames[1].sample_index << "\n";
            }
            std::cout << "frameN_offset=" << file.frames.back().offset << "\n";
            std::cout << "frameN_size=" << file.frames.back().size << "\n";
            std::cout << "frameN_sample=" << file.frames.back().sample_index << "\n";
        }
        // The decode: layers I and II decode to planar float PCM; layer III
        // stays refused with its recorded reason.
        litebird::MpegAudioPcm pcm;
        std::string decode_err;
        litebird::decode_mpeg_audio_layers_1_2(bytes.data(), bytes.size(), pcm, decode_err);
        const char* decode_status = "Unknown";
        switch (pcm.status) {
            case litebird::MpegAudioPcm::Status::Ok: decode_status = "Ok"; break;
            case litebird::MpegAudioPcm::Status::Malformed: decode_status = "Malformed"; break;
            case litebird::MpegAudioPcm::Status::Unsupported: decode_status = "Unsupported"; break;
        }
        std::cout << "decode_layer=" << pcm.layer << "\n";
        std::cout << "decode_status=" << decode_status << "\n";
        std::cout << "decode_mpeg_frames=" << pcm.mpeg_frames << "\n";
        if (pcm.status == litebird::MpegAudioPcm::Status::Ok) {
            std::cout << "pcm_frames=" << pcm.num_frames << "\n";
            std::cout << "pcm_channels=" << pcm.num_channels << "\n";
            std::cout << "pcm_rate=" << pcm.sample_rate << "\n";
            if (want_pcm_out && pcm_out.is_open()) {
                for (const auto& ch : pcm.channels)
                    for (const float v : ch) pcm_out.write(reinterpret_cast<const char*>(&v), 4);
                std::cout << "pcm_written=" << 1 << "\n";
            } else {
                std::cout << "pcm_written=" << 0 << "\n";
                std::cout << "pcm_refused="
                          << (want_pcm_out ? "cannot open the output path" : "no output path was given")
                          << "\n";
            }
        } else {
            std::cout << "pcm_written=" << 0 << "\n";
            std::cout << "pcm_refused=" << decode_err << "\n";
        }
        return 0;
    }

    std::cout << "container=none\n";
    std::cout << "status=NotMp4\n";
    return 0;
}

    if (mode == "--decode-avif") {
        if (argc < 4) return 2;
        const auto file = litebird::AvifContainer::parse(bytes.data(), bytes.size());
        if (file.status != litebird::AvifContainer::Status::Ok) {
            std::cerr << "AVIF decode error (" << litebird::AvifContainer::status_string(file.status)
                      << "): " << file.error << "\n";
            return 1;
        }
        litebird::Av1Decoder::Stream av1;
        std::string av1_error;
        const auto av1_status = litebird::Av1Decoder::inspect(file.primary, av1, av1_error);
        if (av1_status == litebird::Av1Decoder::Status::Malformed ||
            av1_status == litebird::Av1Decoder::Status::TooLarge) {
            std::cerr << "AVIF decode error (" << litebird::Av1Decoder::status_string(av1_status)
                      << "): " << av1_error << "\n";
            return 1;
        }
        auto img = litebird::ImageDecoder::decode_bytes(bytes.data(), bytes.size(), "image/avif");
        if (!img || !img->is_valid()) {
            std::cerr << "AVIF decode error (no_av1_decoder): container Ok ("
                      << file.primary.width << "x" << file.primary.height
                      << ", " << file.primary.payload.size() << " AV1 bytes, OBU inspection="
                      << litebird::Av1Decoder::status_string(av1_status) << ") but ImageDecoder returned null\n";
            return 3;
        }
        if (!write_ppm(argv[3], *img)) {
            std::cerr << "Failed to write PPM\n";
            return 2;
        }
        if (argc >= 5 && !write_rgba(argv[4], *img)) {
            std::cerr << "Failed to write RGBA\n";
            return 2;
        }
        std::cout << img->width << " " << img->height << "\n";
        return 0;
    }

    if (mode == "--fuzz-avif") {
        const auto file = litebird::AvifContainer::parse(bytes.data(), bytes.size());
        if (file.status == litebird::AvifContainer::Status::Ok) {
            litebird::Av1Decoder::Stream av1;
            std::string error;
            (void)litebird::Av1Decoder::inspect(file.primary, av1, error);
        }
        (void)litebird::ImageDecoder::decode_bytes(bytes.data(), bytes.size(), "image/avif");
        return 0;
    }

    if (mode == "--render-svg") {
        if (argc < 4) return 2;
        const float w = (argc >= 6) ? std::strtof(argv[4], nullptr) : -1.0f;
        const float h = (argc >= 6) ? std::strtof(argv[5], nullptr) : -1.0f;
        std::string markup(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        auto doc = litebird::HtmlParser::parse(markup);
        auto svgs = doc->get_elements_by_tag_name("svg");
        if (svgs.empty()) {
            std::cerr << "No <svg> element found\n";
            return 1;
        }
        auto img = litebird::SvgRenderer::render(svgs[0], w, h);
        if (!img || !img->is_valid()) {
            std::cerr << "SVG render returned null\n";
            return 1;
        }
        if (!write_rgba(argv[3], *img)) return 2;
        std::cout << img->width << " " << img->height << "\n";
        return 0;
    }

    if (mode == "--fuzz-jpeg") {
        (void)litebird::JpegDecoder::decode_detailed(bytes.data(), bytes.size());
        return 0;
    }
    if (mode == "--fuzz-gif") {
        (void)litebird::GifDecoder::decode_frames(bytes.data(), bytes.size(), 16);
        return 0;
    }
    if (mode == "--fuzz-svg") {
        std::string markup(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        auto doc = litebird::HtmlParser::parse(markup);
        auto svgs = doc->get_elements_by_tag_name("svg");
        if (!svgs.empty()) {
            (void)litebird::SvgRenderer::render(svgs[0], 64.0f, 64.0f);
        }
        return 0;
    }

    std::cerr << "Unknown mode: " << mode << "\n";
    return 2;
}
