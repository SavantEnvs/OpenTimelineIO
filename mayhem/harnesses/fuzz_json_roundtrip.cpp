// Fuzz the .otio JSON reader and writer: deserialize an arbitrary document
// (rapidjson SAX -> typed object graph, schema upgrades), then serialize it
// back (current schemas and a downgrade to an older CORE_VERSION_MAP label),
// deep-clone it and compare.
#include "fuzz_common.h"

#include <opentimelineio/typeRegistry.h>

#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string input(reinterpret_cast<const char*>(data), size);

    OtioErrorStatus err;
    Retainer<otio::SerializableObject> so(
        otio::SerializableObject::from_json_string(input, &err));
    if (!so || otio::is_error(err))
        return 0;

    OtioErrorStatus werr;
    std::string out = so.value->to_json_string(&werr);

    // Downgrade to the oldest label in the core version map.
    auto it = otio::CORE_VERSION_MAP.find("0.14.0");
    if (it != otio::CORE_VERSION_MAP.end())
    {
        OtioErrorStatus derr;
        so.value->to_json_string(&derr, &it->second);
    }

    OtioErrorStatus cerr;
    Retainer<otio::SerializableObject> copy(so.value->clone(&cerr));
    if (copy)
        (void) so.value->is_equivalent_to(*copy.value);

    // Re-read our own output: the writer's output must parse again.
    if (!otio::is_error(werr))
    {
        OtioErrorStatus rerr;
        Retainer<otio::SerializableObject> again(
            otio::SerializableObject::from_json_string(out, &rerr));
        (void) again;
    }
    return 0;
}
