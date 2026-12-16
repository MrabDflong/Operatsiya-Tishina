#pragma once

#include "IntelligenceCapture.h"
#include "MissionDefinition.h"
#include "PageSlide.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

enum class GridReportResult {
    Incomplete,
    MissingInterception,
    MissingLocal,
    MissingRemote,
    Rejected,
    Accepted,
    AlreadyCompleted,
	AwaitingCommunication
};


class MissionGridReport {
public:

    void setMission(const MissionDefinition* definition, double now) {
        mission = definition;

        completed = false;
        missingPost = 0;

        entry.clear();

        open = false;
        slide.setOpen(false, now);

        statusText = mission
            ? "AWAITING TRANSMISSION"
            : "NO ACTIVE POSITION REPORT";
    }

    int missingPostNumber() const {
        return missingPost;
    }

    void toggle(double now) {
        open = !open;
        slide.setOpen(open, now);
    }

    void onHeadquartersReply(double now, bool accepted) {
        if (accepted) {
            entry.clear();

            open = false;
            slide.setOpen(false, now);

            statusText = "NO ACTIVE POSITION REPORT";
        }
        else {
            statusText = "HQ-04 REPLIED - READ [I] MESSAGES";
        }
    }


    bool isOpen() const {
        return open;
    }

    float visibility(double now) const {
        return slide.visibility(now);
    }

    bool isCompleted() const {
        return completed;
    }

    const std::string& digits() const {
        return entry;
    }

    void setReadinessText(const std::string& text) {
        readinessText = text;
    }

    const std::string& status() const {
        if (statusText == "AWAITING TRANSMISSION") {
            return readinessText;
        }

        return statusText;
    }

    void enterDigit(int digit) {
        if (!open || mission == nullptr || completed || digit < 0 || digit > 9 || entry.size() >= 6) {
            return;
        }

        entry.push_back(static_cast<char>('0' + digit));
        statusText = "AWAITING TRANSMISSION";
    }

    void backspace() {
        if (!open || mission == nullptr || completed || entry.empty()) {
            return;
        }

        entry.pop_back();
        statusText = "AWAITING TRANSMISSION";
    }


    void setConcealAvailable(bool available) {
        concealAvailable = available;
    }

    bool canConceal() const {
        return concealAvailable;
    }

    GridReportResult submit(const std::vector<IntelligenceCapture>& captures, bool interceptionRecovered, bool awaitingCommunication = false) {
        missingPost = 0;

        if (mission == nullptr || completed) {
            statusText = "NO ACTIVE POSITION REPORT";
            return GridReportResult::AlreadyCompleted;
        }

        if (entry.size() != 6) {
            statusText = "ENTER ALL SIX GRID DIGITS";
            return GridReportResult::Incomplete;
        }

        if (!interceptionRecovered) {
            statusText = "VOICE INTERCEPTION REQUIRED";
            return GridReportResult::MissingInterception;
        }


        // --------------------------------------------------
        // Validate collected intelligence
        // --------------------------------------------------

        // Check for a bearing belonging to the current mission.
        auto hasBearing = [&](int postNumber) {
            return std::any_of(
                captures.begin(),
                captures.end(),
                [&](const IntelligenceCapture& record) {
                    const BearingCapture* capture = std::get_if<BearingCapture>(&record);

                    return capture != nullptr &&
                        capture->missionNumber == mission->number &&
                        MapGrid::sameTransmitter(
                            capture->transmissionFrequencyKHz,
                            mission->target.frequencyKHz
                        ) &&
                        capture->postNumber == postNumber;
                }
            );
        };

        auto hasDistance = [&](int postNumber) {
            return std::any_of(
                captures.begin(),
                captures.end(),
                [&](const IntelligenceCapture& record) {
                    const DistanceCapture* capture = std::get_if<DistanceCapture>(&record);

                    return capture != nullptr &&
                        capture->missionNumber == mission->number &&
                        MapGrid::sameTransmitter(
                            capture->transmissionFrequencyKHz,
                            mission->target.frequencyKHz
                        ) &&
                        capture->postNumber == postNumber;
                }
            );
        };

        if (!hasBearing(1)) {
            missingPost = 1;

            statusText = "RP-01 BEARING REQUIRED";

            return GridReportResult::MissingLocal;
        }

       

        // Validate required supporting intelligence.
        for (int postNumber : mission->requiredListeningPosts) {
            if (postNumber == 1) {
                continue;
            }

            const auto report = std::find_if(
                mission->remoteReports.begin(),
                mission->remoteReports.end(),
                [postNumber](const MissionRemoteReport& candidate) {
                    return candidate.postNumber == postNumber;
                }
            );

            bool evidenceReceived = false;

            if (report != mission->remoteReports.end()) {
                switch (report->kind) {
                case RemoteReportKind::Bearing:
                    evidenceReceived = hasBearing(postNumber);
                    break;

                case RemoteReportKind::Distance:
                    evidenceReceived = hasDistance(postNumber);
                    break;

                case RemoteReportKind::Unavailable:
                    break;
                }
            }

            if (!evidenceReceived) {
                missingPost = postNumber;

                statusText = "SUPPORTING INTELLIGENCE REQUIRED";

                return GridReportResult::MissingRemote;
            }


            

        }

        if (awaitingCommunication) {
            statusText = "AWAIT FURTHER COMMUNICATIONS";

            return GridReportResult::AwaitingCommunication;
        }


        // --------------------------------------------------
        // Validate submitted grid reference
        // --------------------------------------------------

        // Example: 153443 = E15.3 / N44.3.
        int eastingDigits = std::stoi(entry.substr(0, 3));
        int northingDigits = std::stoi(entry.substr(3, 3));

        float estimatedEast = eastingDigits / 10.0f;
        float estimatedNorth = northingDigits / 10.0f;

        float distanceKm = std::hypot(
            estimatedEast - mission->target.position.east,
            estimatedNorth - mission->target.position.north
        );

        if (distanceKm <= mission->acceptanceRadiusKm) {
            completed = true;

            statusText = "MISSION " + twoDigitNumber(mission->number) + " COMPLETE";

            return GridReportResult::Accepted;
        }

        statusText = "POSITION NOT CONFIRMED";
        return GridReportResult::Rejected;
    }

private:
    const MissionDefinition* mission = nullptr;

    int missingPost = 0;

    bool open = false;
    bool completed = false;

    PageSlide slide;

    std::string entry;
    std::string statusText = "AWAITING TRANSMISSION";

    std::string readinessText = "RECORDING REQUIRED";

    bool concealAvailable = false;
};
