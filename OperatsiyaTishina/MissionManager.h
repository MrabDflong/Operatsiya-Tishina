#pragma once

#include "MissionDefinition.h"
#include "MissionCommunications.h"

#include <cstddef>
#include <iomanip>
#include <optional>
#include <sstream>
#include <utility>
#include <vector>

class MissionManager {
public:
    MissionManager() : MissionManager({
    {
        1,
        MapGrid::transmitters[0],
        6000, 7200,
        0.5f,
        { 1, 2 },
        {
            {2, 30.0f, RemoteReportKind::Distance},
            {3, 15.0f, RemoteReportKind::Unavailable}
        },
        "../Assets/Audio/Interception_01.wav"
    },
    {
        2,
        MapGrid::transmitters[2],
        7800, 9000,
        0.5f,
        { 1, 3 },
        {
            {2, 8.0f, RemoteReportKind::Unavailable},
            {3, 20.0f, RemoteReportKind::Bearing}
        },
        "../Assets/Audio/Interception_02.wav"
    },
    {
        3,
        MapGrid::transmitters[3],
        10000, 11800,
        0.3f,
        { 1, 2, 3 },
        {
            {2, 12.0f, RemoteReportKind::Bearing},
            {3, 24.0f, RemoteReportKind::Bearing}
        },
        "../Assets/Audio/Interception_03.wav"
        },
        {
            4,
            MapGrid::transmitters[4],
            9000,
            10000,
            0.5f,
            { 1, 2, 3 },
            {
                { 2, 6.0f, RemoteReportKind::Distance },
                { 3, 18.0f, RemoteReportKind::Bearing }
            },
            "../Assets/Audio/Interception_04.wav"
        }



    }) {}


    explicit MissionManager(std::vector<MissionDefinition> definitions)
        : missions(std::move(definitions)) {
    }

    const std::vector<MissionDefinition>& definitions() const {
        return missions;
    }

    const MissionDefinition* current() const {
        if (waitingForNext || currentIndex >= missions.size()) {
            return nullptr;
        }

        return &missions[currentIndex];
    }

    bool isCompleted() const {
        return currentIndex >= missions.size();
    }

    void completeCurrentMission(double now) {
        if (current() == nullptr) {
            return;
        }

        ++currentIndex;
        waitingForNext = !isCompleted();
        nextDirectiveAt = now + directiveDelaySeconds;
    }

    bool update(double now) {
        if (!waitingForNext || now < nextDirectiveAt) {
            return false;
        }

        waitingForNext = false;
        return true;
    }

    int activeVoiceFrequencyKHz() const {
        const MissionDefinition* mission = current();
        return mission ? mission->target.frequencyKHz : 0;
    }

    std::optional<IncomingCommunication> createDirective() const {
        const MissionDefinition* mission = current();

        if (mission == nullptr) {
            return std::nullopt;
        }

        IncomingCommunication message;

        message.sender = "HQ-04";
        message.type = CommunicationType::OperationalDirective;

        std::ostringstream band;
        band << std::fixed << std::setprecision(1)
            << mission->searchMinimumKHz / 1000.0
            << "-"
            << mission->searchMaximumKHz / 1000.0;

        message.text = "SEARCH " + band.str() + " MHZ. RECORD VOICE. TAKE RP-01 BEARING. ";

        message.text += "AWAIT REMOTE REPORTS. ";
        message.text += "SEND SIX-DIGIT GRID.";

        return message;
    }

private:
    const std::vector<MissionDefinition> missions;

    std::size_t currentIndex = 0;

    bool waitingForNext = false;

    double nextDirectiveAt = 0.0;

    static constexpr double directiveDelaySeconds = 0.0;
};