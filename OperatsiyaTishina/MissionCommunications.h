#pragma once

#include "DirectionFinder.h"
#include "RemoteBearingSystem.h"
#include "MissionDefinition.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

enum class CommunicationType {
    BearingReport,
    OperationalDirective,
    PositionReport,
    UnregisteredTransmission,
    DistanceReport
};

struct IncomingCommunication {
    std::string sender;
    std::string text;

    CommunicationType type = CommunicationType::BearingReport;

    int frequencyKHz = 0;

    std::optional<BearingCapture> bearing;
    std::optional<DistanceCapture> distance;

    bool advancesMission = false;

    bool finalHelpPlea = false;

    bool concludesGame = false;
};

class MissionCommunications {
public:
    void setMission(const MissionDefinition* definition);

    void onLocalBearingCaptured(const BearingCapture& capture);

    std::optional<IncomingCommunication> update(float deltaTime, const RemoteBearingSystem& remoteSystem);

private:
    const MissionDefinition* mission = nullptr;

    bool missionStarted = false;

    float elapsedSeconds = 0.0f;

    std::vector<bool> delivered;
};
