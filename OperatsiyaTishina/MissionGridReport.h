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
		const int eastingDigits = std::stoi(entry.substr(0, 3));
		const int northingDigits = std::stoi(entry.substr(3, 3));

		const double east = eastingDigits / 10.0;
		const double north = northingDigits / 10.0;

		struct GridPoint {
			double east;
			double north;
		};

		std::vector<GridPoint> polygon;

		switch (mission->number) {
		case 1:
			polygon = {
				{ 14.96, 44.43 },
				{ 15.32, 44.45 },
				{ 15.45, 44.05 },
				{ 15.09, 44.02 }
			};
			break;

		case 2:
			polygon = {
				{ 13.40, 46.36 },
				{ 14.47, 46.70 },
				{ 14.51, 46.58 },
				{ 13.44, 46.29 }
			};
			break;

		case 3:
			polygon = {
				{ 21.19, 46.19 },
				{ 21.48, 46.64 },
				{ 22.20, 46.69 },
				{ 21.73, 46.23 }
			};
			break;

		case 4:
			polygon = {
				{ 18.38, 43.30 },
				{ 18.57, 43.63 },
				{ 18.66, 43.60 },
				{ 18.47, 43.27 }
			};
			break;

		default:
			statusText = "POSITION NOT CONFIRMED";
			return GridReportResult::Rejected;
		}

		// Additional 100 metre plotting tolerance.
		constexpr double toleranceKm = 0.1;

		bool inside = false;
		bool withinTolerance = false;

		for (std::size_t i = 0; i < polygon.size(); ++i) {
			const GridPoint& a = polygon[i];
			const GridPoint& b = polygon[(i + 1) % polygon.size()];

			// Determine whether point is inside polygon.
			if ((a.north > north) != (b.north > north)) {
				const double edgeEast = a.east + (north - a.north) * (b.east - a.east) / (b.north - a.north);

				if (east < edgeEast) {
					inside = !inside;
				}
			}

			// Find closest point on polygon edge.
			const double dx = b.east - a.east;
			const double dy = b.north - a.north;

			const double t = std::clamp(
				((east - a.east) * dx + (north - a.north) * dy) /
				(dx * dx + dy * dy),
				0.0, 1.0
			);

			const double closestEast = a.east + t * dx;
			const double closestNorth = a.north + t * dy;

			// Calculate distance from submitted point to edge.
			const double distanceKm = std::hypot(east - closestEast, north - closestNorth);

			if (distanceKm <= toleranceKm + 1e-9) {
				withinTolerance = true;
			}
		}

		if (inside || withinTolerance) {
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
