// Test-only host: configure the existing public fallback-path API, then run
// the unmodified application entry point (src/main.cpp compiled with main renamed).
#include "litebird/render/FontRenderer.hpp"
#include <charconv>
#include <string>
#include <vector>

int litebird_cli_main(int argc, char** argv);
int main(int argc,char** argv) {
    if(argc<3)return 2;
    int count=0;
    auto result=std::from_chars(argv[1],argv[1]+std::string(argv[1]).size(),count);
    if(result.ec!=std::errc{} || *result.ptr || count<0 || count>64 || argc<count+3)return 2;
    std::vector<std::string> paths;
    for(int i=0;i<count;++i)paths.emplace_back(argv[2+i]);
    litebird::FontRenderer::instance().set_fallbacks(std::move(paths));
    std::vector<char*> arguments{argv[0]};
    for(int i=count+2;i<argc;++i)arguments.push_back(argv[i]);
    arguments.push_back(nullptr);
    return litebird_cli_main(static_cast<int>(arguments.size()-1),arguments.data());
}
