// Fuzz the editorial-time queries a reader runs on a parsed .otio document:
// every Item/Composition/Transition in the graph (including an orphan root
// object with no parent) gets its range queries, child lookups, and the
// stack/track algorithms (flatten_stack, track_trimmed_to_range).
#include "fuzz_common.h"

#include <opentimelineio/clip.h>
#include <opentimelineio/composition.h>
#include <opentimelineio/item.h>
#include <opentimelineio/serializableCollection.h>
#include <opentimelineio/stack.h>
#include <opentimelineio/stackAlgorithm.h>
#include <opentimelineio/timeline.h>
#include <opentimelineio/track.h>
#include <opentimelineio/trackAlgorithm.h>
#include <opentimelineio/transition.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using otio::Composable;
using otio::Composition;
using otio::Item;
using opentime::RationalTime;
using opentime::TimeRange;

static void query_item(Item* item)
{
    OtioErrorStatus e;
    item->duration(&e);
    item->available_range(&e);
    item->trimmed_range(&e);
    item->visible_range(&e);
    // nullptr error status: the orphan-root code path (fc5c58e).
    item->range_in_parent(nullptr);
    item->trimmed_range_in_parent(nullptr);
    item->range_in_parent(&e);
    item->trimmed_range_in_parent(&e);
}

static void walk(Composable* c, Composable* root, int depth)
{
    if (!c || depth > 64)
        return;
    OtioErrorStatus e;
    if (auto item = dynamic_cast<Item*>(c))
        query_item(item);
    if (auto tr = dynamic_cast<otio::Transition*>(c))
    {
        tr->duration(&e);
        tr->range_in_parent(nullptr);
        tr->trimmed_range_in_parent(nullptr);
    }
    auto comp = dynamic_cast<Composition*>(c);
    if (!comp)
        return;

    comp->range_of_all_children(&e);
    // A non-descendant (the root, when c is not the root) must be rejected.
    if (root != c)
    {
        OtioErrorStatus e2;
        comp->range_of_child(root, &e2);
        comp->trimmed_range_of_child(root, &e2);
    }
    OtioErrorStatus de;
    RationalTime    dur = comp->duration(&de);
    if (!otio::is_error(de))
    {
        OtioErrorStatus e3;
        comp->child_at_time(RationalTime(dur.value() / 2, dur.rate()), &e3);
        comp->children_in_range(TimeRange(RationalTime(0, dur.rate()), dur), &e3);
    }
    OtioErrorStatus fe;
    comp->find_clips(&fe);

    auto children = comp->children();
    for (size_t i = 0; i < children.size(); ++i)
    {
        Composable* child = children[i].value;
        OtioErrorStatus ce;
        comp->range_of_child(child, &ce);
        comp->trimmed_range_of_child(child, &ce);
        comp->range_of_child_at_index(int(i), &ce);
        comp->trimmed_range_of_child_at_index(int(i), &ce);
        comp->handles_of_child(child, &ce);
        if (auto track = dynamic_cast<otio::Track*>(comp))
        {
            OtioErrorStatus ne;
            track->neighbors_of(child, &ne);
        }
        walk(child, root, depth + 1);
    }

    if (auto stack = dynamic_cast<otio::Stack*>(comp))
    {
        OtioErrorStatus se;
        Retainer<otio::Track> flat(otio::flatten_stack(stack, &se));
        (void) flat;
    }
    if (auto track = dynamic_cast<otio::Track*>(comp))
    {
        OtioErrorStatus te;
        TimeRange       r = track->trimmed_range(&te);
        if (!otio::is_error(te))
        {
            OtioErrorStatus te2;
            TimeRange       half(
                RationalTime(r.start_time().value() + r.duration().value() / 4,
                             r.start_time().rate()),
                RationalTime(r.duration().value() / 2, r.duration().rate()));
            Retainer<otio::Track> trimmed(
                otio::track_trimmed_to_range(track, half, &te2));
            (void) trimmed;
        }
    }
}

static void visit(otio::SerializableObject* so)
{
    if (auto tl = dynamic_cast<otio::Timeline*>(so))
    {
        OtioErrorStatus e;
        tl->duration(&e);
        tl->find_clips(&e);
        tl->video_tracks();
        tl->audio_tracks();
        if (tl->tracks())
            walk(tl->tracks(), tl->tracks(), 0);
        return;
    }
    if (auto coll = dynamic_cast<otio::SerializableCollection*>(so))
    {
        for (auto& child: coll->children())
            visit(child.value);
        return;
    }
    if (auto c = dynamic_cast<Composable*>(so))
        walk(c, c, 0);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string     input(reinterpret_cast<const char*>(data), size);
    OtioErrorStatus err;
    Retainer<otio::SerializableObject> so(
        otio::SerializableObject::from_json_string(input, &err));
    if (!so || otio::is_error(err))
        return 0;
    visit(so.value);
    return 0;
}
