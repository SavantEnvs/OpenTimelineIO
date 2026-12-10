// Fuzz the editing algorithms (algo::overwrite/insert/trim/slice/slip/slide/
// ripple/roll/fill/remove) on a parsed .otio document.  The first 16 bytes
// choose the operation, the target child, and the time deltas; the rest is the
// JSON document.  The first Track found (or the root if it is a Track) is
// edited, then re-serialized.
#include "fuzz_common.h"

#include <opentimelineio/algo/editAlgorithm.h>
#include <opentimelineio/clip.h>
#include <opentimelineio/gap.h>
#include <opentimelineio/serializableCollection.h>
#include <opentimelineio/stack.h>
#include <opentimelineio/timeline.h>
#include <opentimelineio/track.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

using opentime::RationalTime;
using opentime::TimeRange;

static constexpr size_t kHeader = 16;

static otio::Track* find_track(otio::SerializableObject* so, int depth = 0)
{
    if (!so || depth > 32)
        return nullptr;
    if (auto t = dynamic_cast<otio::Track*>(so))
        return t;
    if (auto tl = dynamic_cast<otio::Timeline*>(so))
        return find_track(tl->tracks(), depth + 1);
    if (auto comp = dynamic_cast<otio::Composition*>(so))
    {
        for (auto& c: comp->children())
            if (auto t = find_track(c.value, depth + 1))
                return t;
    }
    if (auto coll = dynamic_cast<otio::SerializableCollection*>(so))
    {
        for (auto& c: coll->children())
            if (auto t = find_track(c.value, depth + 1))
                return t;
    }
    return nullptr;
}

static RationalTime make_time(const uint8_t* p, double rate)
{
    int16_t v;
    memcpy(&v, p, sizeof(v));
    return RationalTime(double(v), rate);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < kHeader)
        return -1;
    const uint8_t* h = data;
    std::string    input(reinterpret_cast<const char*>(data + kHeader),
                      size - kHeader);

    OtioErrorStatus err;
    Retainer<otio::SerializableObject> so(
        otio::SerializableObject::from_json_string(input, &err));
    if (!so || otio::is_error(err))
        return 0;
    otio::Track* track = find_track(so.value);
    if (!track)
        return 0;

    OtioErrorStatus de;
    double          rate = track->duration(&de).rate();
    if (otio::is_error(de) || !(rate > 0))
        rate = 24;

    uint8_t      op    = h[0] % 10;
    size_t       nkids = track->children().size();
    otio::Item*  item  = nullptr;
    if (nkids)
        item = dynamic_cast<otio::Item*>(
            track->children()[h[1] % nkids].value);
    RationalTime t1  = make_time(h + 2, rate);
    RationalTime t2  = make_time(h + 4, rate);
    RationalTime dur = make_time(h + 6, rate);
    bool         flag = h[8] & 1;
    auto refpt = static_cast<otio::algo::ReferencePoint>(h[9] % 3);

    // A new clip to place, for the operations that insert one.
    Retainer<otio::Clip> clip(new otio::Clip(
        "fuzz", nullptr,
        TimeRange(RationalTime(0, rate),
                  RationalTime(double(h[10] | (h[11] << 8)), rate))));

    OtioErrorStatus e;
    switch (op)
    {
        case 0:
            otio::algo::overwrite(
                clip.value, track, TimeRange(t1, dur), flag, nullptr, &e);
            break;
        case 1:
            otio::algo::insert(clip.value, track, t1, flag, nullptr, &e);
            break;
        case 2:
            if (item)
                otio::algo::trim(item, t1, t2, nullptr, &e);
            break;
        case 3: otio::algo::slice(track, t1, flag, &e); break;
        case 4:
            if (item)
                otio::algo::slip(item, t1);
            break;
        case 5:
            if (item)
                otio::algo::slide(item, t1);
            break;
        case 6:
            if (item)
                otio::algo::ripple(item, t1, t2, &e);
            break;
        case 7:
            if (item)
                otio::algo::roll(item, t1, t2, &e);
            break;
        case 8: otio::algo::fill(clip.value, track, t1, refpt, &e); break;
        case 9: otio::algo::remove(track, t1, flag, nullptr, &e); break;
    }

    OtioErrorStatus we;
    so.value->to_json_string(&we);
    OtioErrorStatus re;
    track->range_of_all_children(&re);
    return 0;
}
