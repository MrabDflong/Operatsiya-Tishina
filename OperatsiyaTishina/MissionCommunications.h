#pragma once

#include "DirectionFinder.h"
#include "RemoteBearingSystem.h"

#include <optional>
#include <string>

struct IncomingCommunication {
    std::string sender;
    std::string text;

    int frequencyKHz = 0;

    std::optional<BearingCapture> bearing;
};

class MissionCommunications {
public:
    void onLocalBearingCaptured(const BearingCapture& capture);

    std::optional<IncomingCommunication> update(float deltaTime, const RemoteBearingSystem& remoteSystem);

private:
    bool missionStarted = false;

    float elapsedSeconds = 0.0f;

    bool rp02Delivered = false;
    bool rp03Delivered = false;
};
