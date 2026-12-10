// Shared helpers for the OpenTimelineIO fuzz harnesses.
#pragma once

#include <opentimelineio/serializableObject.h>
#include <opentimelineio/version.h>

namespace otio = opentimelineio::OPENTIMELINEIO_VERSION_NS;
using OtioErrorStatus = opentimelineio::OPENTIMELINEIO_VERSION_NS::ErrorStatus;
template <typename T>
using Retainer = otio::SerializableObject::Retainer<T>;
