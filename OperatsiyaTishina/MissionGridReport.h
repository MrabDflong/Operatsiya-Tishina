#pragma once

#include "DirectionFinder.h"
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
    AlreadyCompleted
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

    const std::string& status() const {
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

    GridReportResult submit(const std::vector<BearingCapture>& captures, bool interceptionRecovered) {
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

        for (int post : mission->requiredListeningPosts) {
            bool recorded = std::any_of(captures.begin(), captures.end(),
                [&](const BearingCapture& capture) {
                    return capture.missionNumber == mission->number &&
                        capture.transmissionFrequencyKHz == mission->target.frequencyKHz &&
                        capture.postNumber == post;
                }
            );

            if (!recorded) {
                missingPost = post;

                statusText = listeningPostCallsign(post) + " BEARING REQUIRED";

                return post == 1 ? GridReportResult::MissingLocal : GridReportResult::MissingRemote;
            }
        }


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
};
