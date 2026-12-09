#pragma once

#include "DirectionFinder.h"
#include "MapGrid.h"
#include "PageSlide.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

enum class GridReportResult {
    Incomplete,
    MissingLocal,
    MissingRemote,
    Rejected,
    Accepted,
    AlreadyCompleted
};

class MissionGridReport {
public:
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
        if (!open || completed || digit < 0 || digit > 9 || entry.size() >= 6) {
            return;
        }

        entry.push_back(static_cast<char>('0' + digit));
        statusText = "AWAITING TRANSMISSION";
    }

    void backspace() {
        if (!open || completed || entry.empty()) {
            return;
        }

        entry.pop_back();
        statusText = "AWAITING TRANSMISSION";
    }

    GridReportResult submit(const std::vector<BearingCapture>& captures) {
        if (completed) {
            statusText = "MISSION 01 ALREADY COMPLETE";
            return GridReportResult::AlreadyCompleted;
        }

        if (entry.size() != 6) {
            statusText = "ENTER ALL SIX GRID DIGITS";
            return GridReportResult::Incomplete;
        }

        bool localRecorded = std::any_of(captures.begin(), captures.end(),
            [](const BearingCapture& capture) {
                return capture.transmissionFrequencyKHz == 6532 &&
                    capture.postNumber == 1;
            }
        );

        if (!localRecorded) {
            statusText = "RP-01 BEARING REQUIRED";
            return GridReportResult::MissingLocal;
        }


        bool remoteRecorded = std::any_of(captures.begin(), captures.end(),
            [](const BearingCapture& capture) {
                return capture.transmissionFrequencyKHz == 6532 &&
                    capture.postNumber == 2;
            }
        );

        if (!remoteRecorded) {
            statusText = "RP-02 BEARING REQUIRED";
            return GridReportResult::MissingRemote;
        }


        // Example: 153443 = E15.3 / N44.3.
        int eastingDigits = std::stoi(entry.substr(0, 3));
        int northingDigits = std::stoi(entry.substr(3, 3));

        float estimatedEast = eastingDigits / 10.0f;
        float estimatedNorth = northingDigits / 10.0f;

        const MapGrid::Transmitter* target = MapGrid::findTransmitter(6532);

        if (target == nullptr) {
            statusText = "MISSION TARGET UNAVAILABLE";
            return GridReportResult::Rejected;
        }

        float distanceKm = std::hypot(
            estimatedEast - target->position.east,
            estimatedNorth - target->position.north
        );

        // Degree of plotting error.
        constexpr float acceptanceRadiusKm = 0.5f;

        if (distanceKm <= acceptanceRadiusKm) {
            completed = true;
            statusText = "MISSION 01 COMPLETE";
            return GridReportResult::Accepted;
        }

        // Do not reveal actual position or error distance.
        statusText = "POSITION NOT CONFIRMED";
        return GridReportResult::Rejected;
    }

private:
    bool open = false;
    bool completed = false;

    PageSlide slide;

    std::string entry;
    std::string statusText = "AWAITING TRANSMISSION";
};
