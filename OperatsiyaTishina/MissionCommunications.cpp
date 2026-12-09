#include "MissionCommunications.h"

#include <algorithm>

void MissionCommunications::onLocalBearingCaptured(const BearingCapture& capture) {
    if (capture.postNumber != 1 || capture.transmissionFrequencyKHz != 6532) {
        return;
    }

    if (missionStarted) {
        return;
    }

    missionStarted = true;
    elapsedSeconds = 0.0f;

    rp02Delivered = false;
    rp03Delivered = false;
}

std::optional<IncomingCommunication>MissionCommunications::update(float deltaTime, const RemoteBearingSystem& remoteSystem) {
    if (!missionStarted) {
        return std::nullopt;
    }

    elapsedSeconds += std::clamp(deltaTime, 0.0f, 0.1f);


    // --------------------------------------------------
    // First report: RP-02
    // --------------------------------------------------

    if (!rp02Delivered && elapsedSeconds >= 7.0f) {
        rp02Delivered = true;

        IncomingCommunication message;

        message.sender = "RP-02";
        message.frequencyKHz = 6532;

        message.bearing = remoteSystem.requestReport(2, 6532);

        if (message.bearing) {
            message.text = "SIGNAL IDENTIFIED. DIRECTIONAL " "MEASUREMENT ATTACHED.";
        }
        else {
            message.text = "SIGNAL DETECTED. DIRECTIONAL " "MEASUREMENT UNAVAILABLE.";
        }

        return message;
    }


    // --------------------------------------------------
    // Second report: RP-03
    // --------------------------------------------------

    if (!rp03Delivered && elapsedSeconds >= 15.0f) {
        rp03Delivered = true;

        IncomingCommunication message;

        message.sender = "RP-03";
        message.frequencyKHz = 6532;

        message.text = "DIRECTION-FINDING EQUIPMENT OFFLINE. " "UNABLE TO PROVIDE BEARING.";

        // Intentionally no bearing.

        return message;
    }

    return std::nullopt;
}
