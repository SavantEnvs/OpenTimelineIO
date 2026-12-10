// Fuzz the opentime string parsers: RationalTime::from_timecode and
// from_time_string, and the to_timecode / to_time_string formatters on the
// parsed value.  The first byte picks a rate (standard timecode rates, or 8
// raw bytes as a double), the rest is the string.
#include <opentime/rationalTime.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

using opentime::RationalTime;
namespace ot = opentime::OPENTIME_VERSION_NS;

static const double kRates[] = { 23.976, 23.98, 24, 25, 29.97, 30, 47.952,
                                 48, 50, 59.94, 60, 30000.0 / 1001.0,
                                 24000.0 / 1001.0, 60000.0 / 1001.0, 1, 0 };

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < 1)
        return -1;
    uint8_t sel = data[0];
    data++;
    size--;
    double rate;
    if (sel & 0x80)
    {
        if (size < sizeof(double))
            return -1;
        memcpy(&rate, data, sizeof(double));
        data += sizeof(double);
        size -= sizeof(double);
    }
    else
    {
        rate = kRates[sel % (sizeof(kRates) / sizeof(kRates[0]))];
    }
    std::string s(reinterpret_cast<const char*>(data), size);

    ot::ErrorStatus e1;
    RationalTime    t = RationalTime::from_timecode(s, rate, &e1);
    if (!ot::is_error(e1))
    {
        ot::ErrorStatus e;
        t.to_timecode(rate, ot::IsDropFrameRate::InferFromRate, &e);
        t.to_timecode(rate, ot::IsDropFrameRate::ForceYes, &e);
        t.to_timecode(rate, ot::IsDropFrameRate::ForceNo, &e);
        t.to_time_string();
    }

    ot::ErrorStatus e2;
    RationalTime    u = RationalTime::from_time_string(s, rate, &e2);
    if (!ot::is_error(e2))
    {
        ot::ErrorStatus e;
        u.to_time_string();
        u.to_timecode(rate, ot::IsDropFrameRate::InferFromRate, &e);
    }
    return 0;
}
