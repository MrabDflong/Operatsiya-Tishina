#pragma once

#include "MapGrid.h"

#include <string>
#include <vector>

enum class RemoteReportKind {
    Bearing,
    Distance,
    Unavailable
};

struct MissionRemoteReport {
    int postNumber;
    float delaySeconds;
    RemoteReportKind kind;
};

struct MissionDefinition {
    int number;
    MapGrid::Transmitter target;
    int searchMinimumKHz;
    int searchMaximumKHz;
    float acceptanceRadiusKm;
    std::vector<int> requiredListeningPosts;
    std::vector<MissionRemoteReport> remoteReports;
    std::string voicePath;
};

inline std::string twoDigitNumber(int number) {
    return (number >= 0 && number < 10 ? "0" : "") + std::to_string(number);
}

inline std::string listeningPostCallsign(int number) {
    return "RP-" + twoDigitNumber(number);
}