#pragma once

#include <string>

namespace litebird {

// The seam for what leaves the process (task 1368, step 2): every ask of the
// kernel a page can reach goes through this interface, so that step 3's broker
// can hold the user's rights behind it and step 4's sandbox can deny what it
// must. The engine's files move onto it one a pull request -- Storage first
// (this phase); the loader, the fonts, the images, the browser server, the
// sockets and the OpenSSL dlopen follow. The default backend is today's code:
// direct calls through libc, so the engine behaves as it did.
class Kernel {
public:
    virtual ~Kernel() = default;

    // The whole file at `path` as bytes. False when there is nothing to read
    // (no such file, or it cannot be opened).
    virtual bool read_whole_file(const std::string &path, std::string &out) = 0;

    // `data` becomes the whole file at `path`, created or truncated. False
    // when the file could not be written.
    virtual bool write_whole_file(const std::string &path, const std::string &data) = 0;
};

// The process's seam, and the one way to put another backend in it: a test
// records instead of writing, and step 3's broker will check instead of
// granting. `set_kernel(nullptr)` puts the default back. Not for use from two
// threads at once: a swap while a page runs is a test-time move.
Kernel &kernel();
void set_kernel(Kernel *replacement);

} // namespace litebird
