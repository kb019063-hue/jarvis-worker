#include "litebird/kernel/Kernel.hpp"

#include <fstream>
#include <iterator>
#include <utility>

namespace litebird {

namespace {

// Today's code, behind the interface: the plain libc file I/O the engine has
// always done. What a page's process may ask the kernel for does not change
// while the engine's files move onto the seam, one a pull request.
class DefaultKernel final : public Kernel {
public:
    bool read_whole_file(const std::string &path, std::string &out) override
    {
        std::ifstream in(path, std::ios::binary);
        if (!in.is_open())
            return false;
        std::string data((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
        out = std::move(data);
        return true;
    }

    bool write_whole_file(const std::string &path, const std::string &data) override
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (!out.is_open())
            return false;
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        return out.good();
    }
};

DefaultKernel &default_kernel()
{
    static DefaultKernel the_default;
    return the_default;
}

// The replacement a test has put in (and, in step 3, the broker will hold).
Kernel *g_kernel = nullptr;

} // namespace

Kernel &kernel()
{
    return g_kernel ? *g_kernel : default_kernel();
}

void set_kernel(Kernel *replacement)
{
    g_kernel = replacement;
}

} // namespace litebird
