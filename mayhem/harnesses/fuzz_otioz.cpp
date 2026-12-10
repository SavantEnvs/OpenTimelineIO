// Fuzz the .otioz bundle reader: the vendored minizip-ng zip reader (central
// directory, entry lookup, inflate), the bundle's version.txt/content.otio
// handling, then the JSON deserializer on the extracted timeline.
//
// read_otioz takes a path, so each input is written to a private temp file
// (mkstemp under $TMPDIR) that is removed before returning. Extraction
// (ReadOptions::extract_path) is not used: it writes entry paths taken from
// the input to the filesystem, which would leak state across inputs.
#include "fuzz_common.h"

#include <opentimelineio/bundle.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <unistd.h>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const char* tmp = getenv("TMPDIR");
    std::string tmpl = std::string(tmp && *tmp ? tmp : "/tmp") + "/otioz-XXXXXX";
    int fd = mkstemp(&tmpl[0]);
    if (fd < 0)
        return 0;
    size_t off = 0;
    while (off < size)
    {
        ssize_t n = write(fd, data + off, size - off);
        if (n <= 0)
            break;
        off += size_t(n);
    }
    close(fd);

    OtioErrorStatus err;
    Retainer<otio::SerializableObject> so(
        otio::bundle::read_otioz(tmpl, otio::bundle::ReadOptions(), &err));
    if (so && !otio::is_error(err))
    {
        OtioErrorStatus werr;
        so.value->to_json_string(&werr);
    }
    unlink(tmpl.c_str());
    return 0;
}
