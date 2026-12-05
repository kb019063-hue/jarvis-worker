// Plain-build WOFF 2 container probe for the independent W3C/fontTools
// checks. This is not an alternative sanitizer runner: use the canonical
// own suite.
#include "litebird/render/Woff2Decoder.hpp"
#include <fstream>
#include <iostream>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) return 2;
    std::ifstream file(argv[1], std::ios::binary | std::ios::ate);
    if (!file) return 2;
    const auto size = file.tellg();
    if (size < 0 || size > 32 * 1024 * 1024) return 2;
    std::vector<uint8_t> input(static_cast<std::size_t>(size)), out;
    file.seekg(0);
    if (size && !file.read(reinterpret_cast<char*>(input.data()), size)) return 2;
    if (!litebird::decode_woff2(input, out)) return 1;
    if (argc == 3) {
        std::ofstream result(argv[2], std::ios::binary);
        result.write(reinterpret_cast<const char*>(out.data()), out.size());
        if (!result) return 2;
    }
    std::cout << input.size() << " -> " << out.size() << '\n';
}
