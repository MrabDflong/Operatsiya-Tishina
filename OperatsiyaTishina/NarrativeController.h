#pragma once

#include "MissionCommunications.h"

#include <array>
#include <optional>

class NarrativeController {
public:
    void onMissionStarted(int missionNumber, double now) {
        for (auto& event : events) {
            if (event.missionNumber == missionNumber && event.dueAt < 0.0) {

                event.dueAt = now + event.delaySeconds;
            }
        }
    }

    std::optional<IncomingCommunication> update(double now, bool teleprinterAvailable) {
        if (!teleprinterAvailable) {
            return std::nullopt;
        }

        for (auto& event : events) {
            if (event.delivered || event.dueAt < 0.0 || now < event.dueAt) {

                continue;
            }

            IncomingCommunication message;

            message.sender = "HE-LP";
            message.type = CommunicationType::UnregisteredTransmission;
            message.frequencyKHz = 0;
            message.text = event.text;

            event.delivered = true;

            return message;
        }

        return std::nullopt;
    }

private:
    struct NarrativeEvent {
        int missionNumber;
        double delaySeconds;
        const char* text;

        double dueAt = -1.0;
        bool delivered = false;
    };

    std::array<NarrativeEvent, 2> events{ 
      {
        {
            2,
            15.0,
            "RP-01 CAN YOU HEAR US? "
            "REQUEST CONTACT. CHANNEL UNSAFE."
        },
        {
            3,
            15.0,
            "THE TRANSMITTER YOU REPORTED. "
            "THERE WERE FAMILIES THERE. "
            "DID THEY TELL YOU?"
        }
    } };
};