#pragma once

#include "DirectionFinder.h"
#include "RemoteBearingSystem.h"

#include <variant>

// Collected measurement can be bearing or distance.
using IntelligenceCapture = std::variant<BearingCapture, DistanceCapture>;