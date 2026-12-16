#include "MapGrid.h"
#include "MissionCommunications.h"

#include <algorithm>

void MissionCommunications::setMission(const MissionDefinition* definition) {
    mission = definition;

    missionStarted = false;
    elapsedSeconds = 0.0f;

    delivered.assign(mission ? mission->remoteReports.size() : 0, false);
}

void MissionCommunications::onLocalBearingCaptured(const BearingCapture& capture) {
    if (mission == nullptr ||
        missionStarted ||
        capture.postNumber != 1 ||
        capture.missionNumber != mission->number ||
        !MapGrid::sameTransmitter(
            capture.transmissionFrequencyKHz,
            mission->target.frequencyKHz
        )) {

        return;
    }

    missionStarted = true;
    elapsedSeconds = 0.0f;
}

std::optional<IncomingCommunication> MissionCommunications::update(float deltaTime, const RemoteBearingSystem& remoteSystem) {
    if (mission == nullptr || !missionStarted) {
        return std::nullopt;
    }

    elapsedSeconds += std::clamp(deltaTime, 0.0f, 0.1f);

    for (std::size_t i = 0; i < mission->remoteReports.size(); ++i) {
        const MissionRemoteReport& report = mission->remoteReports[i];

        if (delivered[i] || elapsedSeconds < report.delaySeconds) {

            continue;
        }

        delivered[i] = true;

        IncomingCommunication message;

        message.sender = listeningPostCallsign(report.postNumber);

        message.frequencyKHz = mission->target.frequencyKHz;

        switch (report.kind) {
        case RemoteReportKind::Bearing:
            message.type = CommunicationType::BearingReport;

            message.bearing = remoteSystem.requestReport(report.postNumber, message.frequencyKHz);

            if (message.bearing) {
                message.bearing->missionNumber = mission->number;

                message.text =
                    "SIGNAL IDENTIFIED. "
                    "DIRECTIONAL MEASUREMENT ATTACHED.";
            }
            else {
                message.text =
                    "SIGNAL DETECTED. "
                    "DIRECTIONAL MEASUREMENT UNAVAILABLE.";
            }

            break;

        case RemoteReportKind::Distance:
            message.type = CommunicationType::DistanceReport;

            message.distance = remoteSystem.requestDistanceReport(report.postNumber, message.frequencyKHz);

            if (message.distance) {
                message.distance->missionNumber = mission->number;

                message.text =
                    "BEARING UNAVAILABLE. "
                    "ESTIMATED RANGE ATTACHED.";
            }
            else {
                message.text = "UNABLE TO PROVIDE RANGE ESTIMATE.";
            }

            break;

        case RemoteReportKind::Unavailable:
            message.type = CommunicationType::BearingReport;

            message.text =
                "DIRECTION-FINDING EQUIPMENT OFFLINE. "
                "UNABLE TO PROVIDE BEARING.";

            break;
        }

        return message;
    }

    return std::nullopt;
}