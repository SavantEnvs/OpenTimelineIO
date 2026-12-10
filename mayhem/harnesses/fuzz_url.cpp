// Fuzz bundle::file_from_url: URL scheme handling, percent-decoding and
// Windows drive / UNC path normalisation, applied to the target_url strings
// of media references read from untrusted .otio files.
#include "fuzz_common.h"

#include <opentimelineio/bundle.h>

#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string url(reinterpret_cast<const char*>(data), size);
    auto        f = otio::bundle::file_from_url(url);
    if (f)
    {
        volatile size_t n = f->size();
        (void) n;
    }
    return 0;
}
