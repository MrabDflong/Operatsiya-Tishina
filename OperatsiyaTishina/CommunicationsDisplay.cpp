#include "CommunicationsDisplay.h"
#include "MissionGridReport.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
	struct Vertex {
		float x, y, r, g, b, a;
	};

	struct Colour {
		float r, g, b, a;
	};

	constexpr Colour panel{ 0.882f, 0.812f, 0.647f, 1.0f };
	constexpr Colour panelEdge{ 0.49f, 0.43f, 0.32f, 1.0f };


	constexpr Colour textBright{ 0.13f, 0.15f, 0.13f, 1.0f };
	constexpr Colour textMuted{ 0.32f, 0.32f, 0.27f, 1.0f };

	constexpr Colour warning{ 0.43f, 0.25f, 0.18f, 1.0f };

	constexpr Colour unknownInk{ 0.40f, 0.13f, 0.11f, 1.0f };
	constexpr Colour unknownBodyInk{ 0.12f, 0.09f, 0.07f, 1.0f };

	constexpr Colour paperShadow{ 0.0f, 0.0f, 0.0f, 0.45f };
	constexpr Colour paperRule{ 0.69f, 0.64f, 0.51f, 1.0f };

	constexpr std::size_t messagesPerPage = 3;

	using Glyph = std::array<unsigned char, 7>;

	Glyph glyph(char c) {
		switch (c) {
		case 'A': return { 14,17,17,31,17,17,17 };
		case 'B': return { 30,17,17,30,17,17,30 };
		case 'C': return { 14,17,16,16,16,17,14 };
		case 'D': return { 30,17,17,17,17,17,30 };
		case 'E': return { 31,16,16,30,16,16,31 };
		case 'F': return { 31,16,16,30,16,16,16 };
		case 'G': return { 14,17,16,23,17,17,14 };
		case 'H': return { 17,17,17,31,17,17,17 };
		case 'I': return { 31,4,4,4,4,4,31 };
		case 'J': return { 7,2,2,2,18,18,12 };
		case 'K': return { 17,18,20,24,20,18,17 };
		case 'L': return { 16,16,16,16,16,16,31 };
		case 'M': return { 17,27,21,21,17,17,17 };
		case 'N': return { 17,25,21,19,17,17,17 };
		case 'O': return { 14,17,17,17,17,17,14 };
		case 'P': return { 30,17,17,30,16,16,16 };
		case 'Q': return { 14,17,17,17,21,18,13 };
		case 'R': return { 30,17,17,30,20,18,17 };
		case 'S': return { 15,16,16,14,1,1,30 };
		case 'T': return { 31,4,4,4,4,4,4 };
		case 'U': return { 17,17,17,17,17,17,14 };
		case 'V': return { 17,17,17,17,17,10,4 };
		case 'W': return { 17,17,17,21,21,21,10 };
		case 'X': return { 17,17,10,4,10,17,17 };
		case 'Y': return { 17,17,10,4,4,4,4 };
		case 'Z': return { 31,1,2,4,8,16,31 };
		case '0': return { 14,17,19,21,25,17,14 };
		case '1': return { 4,12,4,4,4,4,14 };
		case '2': return { 14,17,1,2,4,8,31 };
		case '3': return { 30,1,1,14,1,1,30 };
		case '4': return { 2,6,10,18,31,2,2 };
		case '5': return { 31,16,16,30,1,1,30 };
		case '6': return { 14,16,16,30,17,17,14 };
		case '7': return { 31,1,2,4,8,8,8 };
		case '8': return { 14,17,17,14,17,17,14 };
		case '9': return { 14,17,17,15,1,1,14 };
		case ':': return { 0,4,4,0,4,4,0 };
		case '.': return { 0,0,0,0,0,12,12 };
		case ',': return { 0,0,0,0,4,4,8 };
		case '-': return { 0,0,0,31,0,0,0 };
		case '+': return { 0,4,4,31,4,4,0 };
		case '/': return { 1,2,2,4,8,8,16 };
		case '[': return { 14,8,8,8,8,8,14 };
		case ']': return { 14,2,2,2,2,2,14 };
		case '=': return { 0,31,0,31,0,0,0 };
		case '!': return { 4,4,4,4,4,0,4 };
		case '?': return { 14,17,1,2,4,0,4 };
		case '(': return { 2,4,8,8,8,4,2 };
		case ')': return { 8,4,2,2,2,4,8 };
		case ' ': return { 0,0,0,0,0,0,0 };
		default: return { 31,17,1,6,4,0,4 };
		}
	}

	void rectangle(std::vector<Vertex>& out, float x, float y, float w, float h, Colour colour, int width, int height) {
		if (w <= 0 || h <= 0) return;
		auto ndcX = [width](float v) { return 2.0f * v / width - 1.0f; };
		auto ndcY = [height](float v) { return 1.0f - 2.0f * v / height; };
		const float l = ndcX(x), r = ndcX(x + w);
		const float t = ndcY(y), b = ndcY(y + h);
		const Vertex a{ l,t,colour.r,colour.g,colour.b,colour.a };
		const Vertex c{ r,b,colour.r,colour.g,colour.b,colour.a };
		const Vertex v1{ r,t,colour.r,colour.g,colour.b,colour.a };
		const Vertex v2{ l,b,colour.r,colour.g,colour.b,colour.a };
		out.insert(out.end(), { a,v1,c,a,c,v2 });
	}

	void letters(std::vector<Vertex>& out, std::string text, float x, float y, float scale, Colour colour, int width, int height) {
		float cx = x;
		for (unsigned char raw : text) {
			char c = static_cast<char>(std::toupper(raw));
			auto rows = glyph(c);
			for (int row = 0; row < 7; ++row) {
				for (int column = 0; column < 5; ++column) {
					if ((rows[row] >> (4 - column)) & 1) {
						rectangle(out, cx + column * scale, y + row * scale, scale, scale, colour, width, height);
					}
				}
			}
			cx += 6 * scale;
		}
	}

	// Draw signed developer credit on rectangular quad.
	void signatureQuad(std::vector<Vertex>& out, float x, float y, float scale, int width, int height) {
		rectangle(
			out,
			x,
			y,
			236.0f * scale,
			30.0f * scale,
			textBright,
			width,
			height
		);

		const std::string signature = "SIGNED: ROMAN GRIXTI";
		const float textScale = 1.6f * scale;

		const float textWidth = (static_cast<float>(signature.size()) * 6.0f - 1.0f) * textScale;

		const float textHeight = 7.0f * textScale;

		letters(
			out,
			signature,
			x + (236.0f * scale - textWidth) * 0.5f,
			y + (30.0f * scale - textHeight) * 0.5f,
			textScale,
			panel,
			width,
			height
		);
	}


	std::string printedPrefix(const std::string& text, std::size_t& remaining) {
		const std::size_t count = std::min(text.size(), remaining);

		remaining -= count;

		return text.substr(0, count);
	}


	// Wrap on words and hard-limit unusually long tokens.
	std::vector<std::string> wrap(const std::string& text, std::size_t columns) {
		std::istringstream words(text);
		std::vector<std::string> lines;
		std::string line, word;
		while (words >> word) {
			while (word.size() > columns) {
				if (!line.empty()) { lines.push_back(line); line.clear(); }
				lines.push_back(word.substr(0, columns));
				word.erase(0, columns);
			}
			if (!line.empty() && line.size() + 1 + word.size() > columns) {
				lines.push_back(line);
				line.clear();
			}
			if (!word.empty()) {
				if (!line.empty()) line += ' ';
				line += word;
			}
		}
		if (!line.empty()) lines.push_back(line);
		return lines;
	}

	void frame(std::vector<Vertex>& out, float x, float y, float w, float h, int width, int height) {

		rectangle(out, x + 7, y + 8, w, h, paperShadow, width, height);

		rectangle(out, x, y, w, h, panel, width, height);

		rectangle(out, x, y, w, 2, panelEdge, width, height);
		rectangle(out, x, y + h - 2, w, 2, panelEdge, width, height);
		rectangle(out, x, y, 2, h, panelEdge, width, height);
		rectangle(out, x + w - 2, y, 2, h, panelEdge, width, height);

		rectangle(out, x + 25, y + 3, 1, h - 6, paperRule, width, height);

		for (float holeY = y + 17; holeY < y + h - 15; holeY += 25) {

			rectangle(out, x + 12, holeY, 5, 5, panelEdge, width, height);
		}
	}
}

CommunicationsDisplay::CommunicationsDisplay() {
	glGenVertexArrays(1, &vao);
	glGenBuffers(1, &vbo);
	glBindVertexArray(vao);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<const void*>(2 * sizeof(float)));
	glEnableVertexAttribArray(1);
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
}

CommunicationsDisplay::~CommunicationsDisplay() {
	glDeleteBuffers(1, &vbo);
	glDeleteVertexArrays(1, &vao);
}


std::size_t CommunicationsDisplay::Entry::printedCharacters(double now) const {
	if (printDuration <= 0.0 || now >= printStartedAt + printDuration) {

		return (std::numeric_limits<std::size_t>::max)();
	}

	const double elapsed = now - printStartedAt;

	double progress = std::clamp(
		elapsed / printDuration,
		0.0,
		1.0
	);

	const double startDelay = 0.08;

	const double finishDelay =
		type == CommunicationType::UnregisteredTransmission
		? 0.08
		: 0.20;

	progress = std::clamp(
		(progress - startDelay) /
		(1.0 - startDelay - finishDelay),
		0.0,
		1.0
	);

	if (type == CommunicationType::UnregisteredTransmission) {
		if (progress < 0.40) {
			progress = progress / 0.40 * 0.48;
		}
		else if (progress < 0.58) {
			progress = 0.48;
		}
		else {
			progress = 0.48 + (progress - 0.58) / 0.42 * 0.52;
		}
	}

	if (progress >= 1.0) {
		return (std::numeric_limits<std::size_t>::max)();
	}

	const std::size_t totalCharacters =
		sender.size() +
		headline.size() +
		bearingText.size() +
		description.size() +
		3;

	return static_cast<std::size_t>(totalCharacters * progress);
}


void CommunicationsDisplay::receive(const IncomingCommunication& message) {
	pendingMessages.push_back(message);
}

void CommunicationsDisplay::beginPrinting(const IncomingCommunication& message, double now, double duration) {
	Entry entry;
	entry.sender = message.sender;
	entry.description = message.text;
	entry.type = message.type;

	entry.printStartedAt = now;
	entry.printDuration = duration;

	//entry.headline = message.sender == "HQ-04" ? "POSITION REPORT" : "FREQUENCY " + std::to_string(message.frequencyKHz) + " KHZ";

	switch (message.type) {
	case CommunicationType::OperationalDirective:
		entry.headline = "OPERATIONAL DIRECTIVE";
		break;

	case CommunicationType::PositionReport:
		entry.headline = "POSITION REPORT";
		break;

	case CommunicationType::BearingReport:
	case CommunicationType::DistanceReport:
		entry.headline = "FREQUENCY " + std::to_string(message.frequencyKHz) + " KHZ";
		break;

	case CommunicationType::UnregisteredTransmission:
		entry.headline = "UNKNOWN SOURCE";
		break;
	}

	if (message.type == CommunicationType::UnregisteredTransmission) {
		entry.bearingText = "AUTHENTICATION FAILED";
	}
	else if (message.distance) {
		std::ostringstream value;

		value << std::fixed << std::setprecision(1)
			<< "DISTANCE " << message.distance->distanceKm
			<< " +/- " << message.distance->uncertaintyKm
			<< " KM";

		entry.bearingText = value.str();
	}
	else if (message.type == CommunicationType::DistanceReport) {
		entry.bearingText = "DISTANCE UNAVAILABLE";
	}
	else if (message.bearing) {
		std::ostringstream value;
		value << std::fixed << std::setprecision(1)
			<< "BEARING " << message.bearing->bearingDegrees
			<< " +/- " << message.bearing->uncertaintyDegrees
			<< " DEG";
		entry.bearingText = value.str();
	}
	else if (message.type == CommunicationType::OperationalDirective) {
		entry.bearingText = "PRIORITY: INTERCEPTION";
	}
	else if (message.type == CommunicationType::PositionReport) {
		entry.bearingText = "HEADQUARTERS RESPONSE";
	}
	else {
		entry.bearingText = "BEARING UNAVAILABLE";
	}

	messages.push_back(std::move(entry));
	if (messages.size() > 32) {
		messages.pop_front();
		if (lastReadCount > 0) --lastReadCount;
	}
	latestArrival = now;
	printEndsAt = now + duration;

	notificationEndsAt = now + std::max(
		notificationDurationSeconds,
		duration + minimumReadingSeconds
	);

	logPage = 0;

	if (logOpen) {
		lastReadCount = messages.size();
	}
}


CommunicationsDisplay::PrintUpdate CommunicationsDisplay::updatePrinting(double now, double routineDuration, double unknownDuration) {
	PrintUpdate result;

	if (activePrint && now >= printEndsAt) {
		result.finished = std::move(activePrint);
		activePrint.reset();
	}

	if (!activePrint && !pendingMessages.empty() && now >= notificationEndsAt) {

		activePrint.emplace(std::move(pendingMessages.front()));

		pendingMessages.pop_front();

		const bool unregistered = activePrint->type == CommunicationType::UnregisteredTransmission;

		const double duration = std::max(0.5, unregistered ? unknownDuration : routineDuration);

		beginPrinting(*activePrint, now, duration);

		result.started = activePrint->type;
	}

	return result;
}


void CommunicationsDisplay::toggleLog(double now) {
	logOpen = !logOpen;

	logSlide.setOpen(logOpen, now);

	if (logOpen) {
		lastReadCount = messages.size();
		logPage = 0;
	}
}

void CommunicationsDisplay::olderPage() {
	if (logOpen && (logPage + 1) * messagesPerPage < messages.size()) {
		++logPage;
	}
}

void CommunicationsDisplay::newerPage() {
	if (logOpen && logPage > 0) {
		--logPage;
	}
}

void CommunicationsDisplay::draw(const Shader& shader, int width, int height, double now, const MissionGridReport* gridReport,
	bool showMainMenu, bool pausedMenu, OperationEnding ending) const {

	if (width < 120 || height < 100) return;
	std::vector<Vertex> mesh;
	mesh.reserve(20000);
	const float scale = (width < 900) ? 1.5f : 2.0f;
	const float line = scale * 10;

	const float margin = 22.0f;

	const float logVisibility = logSlide.visibility(now);


	if (showMainMenu) {

		const float w = (std::min)(
			static_cast<float>(width) - 44.0f,
			720.0f
			);

		const float h = (std::min)(
			static_cast<float>(height) - 44.0f,
			408.0f
			);

		const float x = (static_cast<float>(width) - w) * 0.5f;

		const float y = (static_cast<float>(height) - h) * 0.5f;

		const float menuScale = (std::min)(
			w / 600.0f,
			h / 340.0f
			);

		frame(mesh, x, y, w, h, width, height);

		letters(
			mesh,
			ending != OperationEnding::None ? "SECTOR 04 / FINAL ASSESSMENT" : "DIRECTORATE OF STATE SECURITY / SECTOR 04",
			x + 38.0f * menuScale,
			y + 20.0f * menuScale,
			1.8f * menuScale,
			textMuted, width, height
		);

		signatureQuad(
			mesh,
			x + w - 266.0f * menuScale,
			y + h - 88.0f * menuScale,
			menuScale,
			width,
			height
		);

		rectangle(
			mesh,
			x + 38.0f * menuScale,
			y + 50.0f * menuScale,
			w - 66.0f * menuScale,
			1.0f,
			panelEdge, width, height
		);

		letters(
			mesh,
			ending != OperationEnding::None ? "OPERATION CONCLUDED" : "OPERATSIYA TISHINA",
			x + 38.0f * menuScale,
			y + 78.0f * menuScale,
			4.0f * menuScale,
			textBright, width, height
		);

		letters(
			mesh,
			ending == OperationEnding::Reported ? "DIRECTIVE FULFILLED" : ending == OperationEnding::Concealed ?
			"OPERATOR UNDER REVIEW" : pausedMenu ? "OPERATION PAUSED" : "SIGNALS INTELLIGENCE DIVISION",
			x + 38.0f * menuScale,
			y + 121.0f * menuScale,
			2.0f * menuScale,
			textMuted, width, height
		);

		// Menu options.
		if (pausedMenu) {

			const float optionScale = 2.0f * menuScale;

			letters(
				mesh,
				ending != OperationEnding::None ? "[ENTER/ESC] MAIN MENU" : "[ENTER/ESC] RESUME",
				x + 38.0f * menuScale,
				y + 180.0f * menuScale,
				optionScale,
				textBright, width, height
			);

			letters(
				mesh,
				"[R] RESTART OPERATION",
				x + 38.0f * menuScale,
				y + 207.0f * menuScale,
				optionScale,
				textMuted, width, height
			);

			letters(
				mesh,
				"[M] MAIN MENU",
				x + 38.0f * menuScale,
				y + 234.0f * menuScale,
				optionScale,
				textMuted, width, height
			);

			letters(
				mesh,
				"[Q] EXIT",
				x + 38.0f * menuScale,
				y + 261.0f * menuScale,
				optionScale,
				textMuted, width, height
			);
		}
		else {

			letters(
				mesh,
				"[ENTER] BEGIN OPERATION",
				x + 38.0f * menuScale,
				y + 188.0f * menuScale,
				2.5f * menuScale,
				textBright, width, height
			);

			letters(
				mesh,
				"[ESC] EXIT",
				x + 38.0f * menuScale,
				y + 232.0f * menuScale,
				2.5f * menuScale,
				textMuted, width, height
			);
		}

		rectangle(
			mesh,
			x + 38.0f * menuScale,
			y + h - 48.0f * menuScale,
			w - 66.0f * menuScale,
			1.0f,
			panelEdge, width, height
		);

		letters(
			mesh,
			"CLASSIFIED / AUTHORISED PERSONNEL ONLY",
			x + 38.0f * menuScale,
			y + h - 32.0f * menuScale,
			1.8f * menuScale,
			warning, width, height
		);
	}
	else if (logOpen || logVisibility > 0.001f) {
		float w = std::min(
			static_cast<float>(width) - 2.0f * margin,
			600.0f
		);

		float h = std::min(
			static_cast<float>(height) - 2.0f * margin,
			585.0f
		);

		float x = -w - 12.0f + (w + margin + 12.0f) * logVisibility;

		float y = margin;

		frame(mesh, x, y, w, h, width, height);

		letters(
			mesh,
			"SECTOR 04 / TELEPRINTER",
			x + 38, y + 17,
			scale, textMuted, width, height
		);

		letters(
			mesh,
			"INCOMING COMMUNICATIONS",
			x + 38, y + 38,
			scale, textBright, width, height
		);

		rectangle(
			mesh,
			x + 38, y + 65,
			w - 62, 1,
			panelEdge, width, height
		);

		const std::size_t first = logPage * messagesPerPage;

		const std::size_t count = first < messages.size() ? std::min(messagesPerPage, messages.size() - first) : 0;

		const float top = y + 83.0f;
		const float footer = y + h - 44.0f;

		const float step = (footer - top) / static_cast<float>(messagesPerPage);

		const std::size_t maxDescriptionLines = step >= 119.0f ? 3 : 2;

		const std::size_t columns = static_cast<std::size_t>(std::max(8.0f, (w - 76.0f) / (6.0f * scale)));

		for (std::size_t i = 0; i < count; ++i) {
			const Entry& entry =
				messages[
					messages.size() - 1 - first - i
				];

			float yy = top + static_cast<float>(i) * step;

			const bool unregistered = entry.type == CommunicationType::UnregisteredTransmission;

			std::size_t remaining = entry.printedCharacters(now);

			if (unregistered) {
				rectangle(
					mesh,
					x + 31,
					yy,
					3.0f,
					step - 17.0f,
					unknownInk,
					width,
					height
				);
			}

			letters(
				mesh,
				printedPrefix(
					entry.sender + "   " + entry.headline,
					remaining
				),
				x + 38, yy,
				scale,
				unregistered ? unknownInk : warning,
				width, height
			);

			letters(
				mesh,
				printedPrefix(entry.bearingText, remaining),
				x + 38, yy + line,
				scale,
				unregistered ? unknownInk : textBright,
				width, height
			);

			const auto wrapped = wrap(entry.description, columns);

			for (std::size_t j = 0; j < std::min(maxDescriptionLines, wrapped.size()); ++j) {

				letters(
					mesh,
					printedPrefix(wrapped[j], remaining),
					x + 38,
					yy + (2 + j) * line,
					scale,
					unregistered ? unknownBodyInk : textMuted,
					width, height
				);

				if (remaining > 0 && j + 1 < wrapped.size()) {
					--remaining;
				}
			}


			if (i + 1 < count) {
				rectangle(
					mesh,
					x + 38,
					yy + step - 11.0f,
					w - 65,
					1,
					paperRule,
					width,
					height
				);
			}
		}


		rectangle(
			mesh,
			x + 38, y + h - 41,
			w - 65, 1,
			panelEdge, width, height
		);

		letters(
			mesh,
			"[I] CLOSE  [,] OLDER  [.] NEWER",
			x + 38,
			y + h - 28,
			scale * 0.80f,
			textMuted, width, height
		);

		// Current history page.
		const std::size_t pages = (messages.size() + messagesPerPage - 1) / messagesPerPage;

		letters(
			mesh,
			"PAGE " + std::to_string(logPage + 1) +
			"/" + std::to_string(
				std::max<std::size_t>(1, pages)
			),
			x + w - 125,
			y + h - 28,
			scale * 0.80f,
			textMuted, width, height
		);
	}
	else if (!messages.empty() && now < notificationEndsAt) {

		const Entry& entry = messages.back();

		const bool unregistered = entry.type == CommunicationType::UnregisteredTransmission;

		std::size_t remaining = entry.printedCharacters(now);

		float w = std::min(
			static_cast<float>(width) - 2.0f * margin,
			560.0f
		);

		float h = 220.0f;

		const double age = now - latestArrival;

		float incomingVisibility = std::min(
			PageSlide::ease(static_cast<float>(age / PageSlide::duration)),
			PageSlide::ease(static_cast<float>((notificationEndsAt - now) / PageSlide::duration))
		);

		float x = -w - 12.0f + (w + margin + 12.0f) * incomingVisibility;

		float y = margin;

		frame(mesh, x, y, w, h, width, height);

		if (unregistered) {
			rectangle(
				mesh,
				x + 31,
				y + 17,
				3.0f,
				h - 62.0f,
				unknownInk,
				width,
				height
			);
		}

		letters(
			mesh,
			"INCOMING / " + printedPrefix(
				entry.sender,
				remaining
			),
			x + 38, y + 17,
			scale,
			unregistered ? unknownInk : warning,
			width, height
		);

		printedPrefix("   ", remaining);

		rectangle(
			mesh,
			x + 38, y + 44,
			w - 62, 1,
			panelEdge, width, height
		);

		letters(
			mesh,
			printedPrefix(entry.headline, remaining),
			x + 38, y + 59,
			scale,
			unregistered ? unknownInk : textMuted,
			width, height
		);

		letters(
			mesh,
			printedPrefix(entry.bearingText, remaining),
			x + 38, y + 81,
			scale,
			unregistered ? unknownInk : textBright,
			width, height
		);

		const std::size_t columns = static_cast<std::size_t>(std::max(8.0f, (w - 76.0f) / (6.0f * scale)));

		const auto wrapped = wrap(entry.description, columns);

		for (std::size_t i = 0; i < std::min<std::size_t>(3, wrapped.size()); ++i) {
			letters(
				mesh,
				printedPrefix(wrapped[i], remaining),
				x + 38,
				y + 110 + i * line,
				scale,
				unregistered ? unknownBodyInk : textMuted,
				width, height
			);

			if (remaining > 0 && i + 1 < wrapped.size()) {
				--remaining;
			}
		}

		rectangle(
			mesh,
			x + 38, y + h - 39,
			w - 62, 1,
			panelEdge, width, height
		);

		letters(
			mesh,
			"[I] MESSAGE LOG",
			x + 38, y + h - 27,
			scale * 0.85f,
			textMuted, width, height
		);
	}


	else if (!messages.empty()) {
		float w = 305.0f;

		float x = margin;
		float y = margin;

		frame(
			mesh,
			x, y,
			w, 42.0f,
			width, height
		);

		std::size_t unread = messages.size() - std::min(
			messages.size(),
			lastReadCount
		);

		bool unknownUnread = false;

		for (std::size_t i = messages.size() - unread; i < messages.size(); ++i) {

			if (messages[i].type == CommunicationType::UnregisteredTransmission) {
				unknownUnread = true;
				break;
			}
		}

		if (unknownUnread) {
			rectangle(
				mesh,
				x + 31,
				y + 8,
				3.0f,
				26.0f,
				unknownInk,
				width,
				height
			);
		}

		letters(
			mesh,
			"COMMS [I]  UNREAD " +
			std::to_string(unread) +
			(unknownUnread ? " !!" : ""),
			x + 38,
			y + 13,
			1.5f,
			unknownUnread ? unknownInk : textBright,
			width,
			height
		);
	}


	// --------------------------------------------------
	// Paper position-report form
	// --------------------------------------------------

	if (!showMainMenu && gridReport != nullptr && gridReport->visibility(now) > 0.001f) {

		float visibility = gridReport->visibility(now);

		float w = std::min(
			static_cast<float>(width) - 44.0f,
			560.0f
		);

		float h = std::min(
			static_cast<float>(height) - 44.0f,
			310.0f
		);

		float x = (static_cast<float>(width) - w) * 0.5f;

		float visibleY = (static_cast<float>(height) - h) * 0.5f;

		float hiddenY = static_cast<float>(height) + 12.0f;

		float y = hiddenY + (visibleY - hiddenY) * visibility;

		frame(mesh, x, y, w, h, width, height);

		letters(
			mesh,
			"SECTOR 04 / HEADQUARTERS",
			x + 38, y + 19,
			scale, textMuted, width, height
		);

		letters(
			mesh,
			"POSITION REPORT",
			x + 38, y + 47,
			scale, textBright, width, height
		);

		rectangle(
			mesh,
			x + 38, y + 75,
			w - 66, 1,
			panelEdge, width, height
		);

		letters(
			mesh,
			"TARGET: UNIDENTIFIED TRANSMITTER",
			x + 38, y + 93,
			scale, textMuted, width, height
		);

		std::string entered = gridReport->digits();

		// Display entry as two groups of three digits.
		std::string east = entered.substr(0, std::min<std::size_t>(3, entered.size()));

		std::string north = entered.size() > 3 ? entered.substr(3, 3) : "";

		east.append(3 - east.size(), '-');
		north.append(3 - north.size(), '-');

		letters(
			mesh,
			"EASTING    NORTHING",
			x + 38, y + 132,
			scale, textMuted, width, height
		);

		letters(
			mesh,
			east + "        " + north,
			x + 38, y + 156,
			scale * 1.5f, textBright, width, height
		);

		letters(
			mesh,
			gridReport->canConceal()
			? "[SHIFT+X] REPORT SOURCE LOST"
			: "SIX-FIGURE GRID REFERENCE",
			x + 38, y + 192,
			scale, textMuted, width, height
		);

		// Mission validation.
		letters(
			mesh,
			gridReport->status(),
			x + 38, y + 223,
			scale, warning, width, height
		);

		rectangle(
			mesh,
			x + 38, y + h - 44,
			w - 66, 1,
			panelEdge, width, height
		);

		letters(
			mesh,
			"[G] CLOSE  [ENTER] SEND  [BACKSPACE] EDIT",
			x + 38, y + h - 29,
			scale * 0.75f,
			textMuted, width, height
		);
	}



	// Overlay.
	if (!diagnosticsText.empty()) {

		const float diagnosticScale = 1.5f;
		const float lineHeight = 16.0f;

		const float panelX = 12.0f;
		const float panelY = 12.0f;
		const float panelWidth = 330.0f;

		const float panelHeight = 184.0f;

		rectangle(
			mesh,
			panelX,
			panelY,
			panelWidth,
			panelHeight,
			panelEdge,
			width,
			height
		);

		float textY = panelY + 12.0f;

		size_t start = 0;

		while (start < diagnosticsText.size()) {

			size_t end = diagnosticsText.find('\n', start);

			std::string line = diagnosticsText.substr(
				start,
				end == std::string::npos
				? std::string::npos
				: end - start
			);

			letters(
				mesh,
				line,
				panelX + 12.0f,
				textY,
				diagnosticScale,
				textBright,
				width,
				height
			);

			textY += lineHeight;

			if (end == std::string::npos) {
				break;
			}

			start = end + 1;
		}
	}

	if (mesh.empty()) return;

	GLboolean wasDepth = glIsEnabled(GL_DEPTH_TEST);
	GLboolean wasBlend = glIsEnabled(GL_BLEND);
	GLint previousVAO = 0, previousBuffer = 0, previousProgram = 0;
	GLint previousBlendSrc = 0, previousBlendDst = 0;
	glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVAO);
	glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
	glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
	glGetIntegerv(GL_BLEND_SRC_RGB, &previousBlendSrc);
	glGetIntegerv(GL_BLEND_DST_RGB, &previousBlendDst);

	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	shader.use();
	glBindVertexArray(vao);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.size() * sizeof(Vertex)), mesh.data(), GL_STREAM_DRAW);
	glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(mesh.size()));

	glBindVertexArray(static_cast<GLuint>(previousVAO));
	glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
	glUseProgram(static_cast<GLuint>(previousProgram));
	glBlendFunc(static_cast<GLenum>(previousBlendSrc), static_cast<GLenum>(previousBlendDst));
	if (!wasDepth) glDisable(GL_DEPTH_TEST); else glEnable(GL_DEPTH_TEST);
	if (!wasBlend) glDisable(GL_BLEND);
}



void CommunicationsDisplay::drawFieldManual(const Shader& shader, int width, int height, int page) const {

	if (width <= 0 || height <= 0) {
		return;
	}

	struct ManualPage {
		const char* heading;
		std::vector<std::string> lines;
	};

	static const std::array<ManualPage, fieldManualPageCount> pages = { {

		// Page 1 - Operational procedure
		{
			"OPERATIONAL PROCEDURE",
			{
				"Read HQ instructions in COMMS [I].",
				"Search the assigned band and identify voice traffic.",
				"Fine tune and adjust gain and receiver bandwidth.",
				"Record a clear voice interception.",
				"Capture a stable RP-01 bearing using the bearing CRT.",
				"Wait for supporting reports to finish printing.",
				"Review the signal measurement log on the plotting map.",
				"Plot the bearing lines and any reported distances.",
				"Use overlapping measurements to estimate the source.",
				"Submit the six-digit grid to HQ using [G].",
				"Read the reply before beginning the next assignment.",
				"",
				"Bearings are clockwise from map north.",
				"One large map square represents 1 km.",
				"One small map square represents 100 m."
			}
		},

		// Page 2 - Movement and navigation
		{
			"MOVEMENT AND NAVIGATION",
			{
				"W / A / S / D   Walk when standing",
				"Right drag      Look around when standing",
				"Mouse wheel     Zoom in or out",
				"Left click      Focus on equipment",
				"1/ 2/ 3/ 4      Signal / playback / bearing CRT /",
				"                Focus on the plotting map",
				"Right click     Deselect / close map document / stand",
				"ESC             Pause the operation",
				"",
				"       MAIN AND PAUSE MENU",
				"Enter             Start / resume",
				"ESC               Exit main menu / resume when paused",
				"R / M / Q         Restart / main menu / quit",
				"H                 Open or close this manual"
			}
		},

		// Page 3 - Radio equipment
		{
			"RADIO AND INTERCEPTION EQUIPMENT",
			{
				"Left drag TUNING knob      Coarse tune (25 kHz)",
				"Left / Right (radio view)  Coarse tune",
				"Left drag FINE TUNE knob   Fine tune (1 kHz)",
				"Left drag GAIN knob        Adjust gain",
				"Left drag BANDWIDTH knob   Adjust bandwidth",
				"Up / Down                  Widen / narrow bandwidth",
				"M or click MUTE            Toggle radio mute",
				"",
				"R or click RECORD          Begin a new recording",
				"P or click PLAY            Start / stop playback",
				"B or click BEARING         Capture a stable bearing",
				"",
				"R / P and bandwidth keys also work in monitor views.",
				"Use B from a monitor view and wait for a stable trace.",
				"Check recording quality before reporting a position."
			}
		},

		// Page 4 - Map and plotting instruments
		{
			"MAP AND PLOTTING INSTRUMENTS",
			{
				"4 or click map       Focus on map",
				"Mouse wheel          Zoom",
				"Middle drag          Pan map",
				"W / A / S / D        Pan north / west / south / east",
				"",
				"Left click tool      Select drawing instrument",
				"Left drag tool       Move from its grabbed point",
				"Q / E                Rotate anticlockwise / clockwise",
				"Shift + Q / E        Rotate slowly",
				"Page Up / Page Down  Snap and rotate 90 degrees",
				"Home                 Reset selected orientation",
				"Ctrl + Home          Reset instruments",
				"C                    Centre protractor/compass at cursor",
				"Right click          Deselect tool or return to room",
				"Empty map click      Deselect ordinary tools",
				"Pencil and compass modes remain active on empty clicks."
			}
		},

		// Page 5 - Pencil and bearing plotting
		{
			"PENCIL AND BEARING PLOTTING",
			{
				"P                            Toggle pencil mode",
				"Left drag                    Draw freehand",
				"Shift + left drag near ruler Draw along drawing edge",
				"Shift + left click near arc  Mark protractor graduation",
				"Ctrl + left click            Erase nearest whole stroke",
				"Ctrl + Z                     Undo last drawing action",
				"Ctrl + Backspace             Clear all markings",
				"Right click                  Leave pencil mode",
				"",
				"Align the protractor centre with a listening post.",
				"Read its bearing clockwise from north.",
				"Mark the required graduation with the pencil.",
				"Align the ruler with the station and bearing mark.",
				"Draw or extend the line using the ruler edge.",
				"Draw uncertainty limits if required."
			}
		},

		// Page 6 - Drawing compass
		{
			"DRAWING COMPASS",
			{
				"V or click compass       Select / toggle compass mode",
				"Left drag compass        Move from its grabbed point",
				"C                        Place needle under cursor",
				"Up / Down                Open / close compass",
				"Shift + Up / Down        Fine opening adjustment",
				"Q / E                    Rotate around the needle",
				"Shift + Q / E            Fine rotation",
				"Page Up / Page Down      Snap and rotate 90 degrees",
				"Home                     Reset compass orientation",
				"Shift + left drag lead   Rotate and draw an arc",
				"Release left button      Finish arc",
				"Right click              Deselect / cancel unfinished arc",
				"P                        Switch to pencil mode",
				"Click ruler/protractor   Switch if compass not in way",
				"Set the radius using the map grid or ruler.",
				"Use pencil to delete specific marks."
			}
		},

		// Page 7 - Communications and reporting
		{
			"COMMUNICATIONS AND POSITION REPORTING",
			{
				"I                   Open / close incoming communications",
				"Comma / Full stop   Older / newer messages",
				"L (map view)        Open / close signal measurement log",
				"[ / ]               Older / newer measurements",
				"G (map view)        Open / close position report",
				"0-9 / keypad        Enter six grid digits",
				"Backspace           Delete last digit (hold to repeat)",
				"Enter               Submit to HQ",
				"Shift + X           Alternative report, when offered",
				"Right click         Close active map document",
				"",
				"First three digits: easting. Last three: northing.",
				"Read east first, then north, to the nearest 100 m.",
				"Example: E 10.2 / N 40.3 becomes 102403.",
				"Required intelligence must be received before reporting."
			}
		},

		// Page 8 - Debugging controls
		{
			"DEVELOPMENT AND TESTING CONTROLS",
			{
				"F1                  Toggle debug orbit camera",
				"Arrow keys          Rotate the debug orbit camera",
				"Mouse wheel         Zoom debug orbit camera",
				"F3                  Toggle unrestricted standing movement",
				"Q / E               Move down / up in unrestricted mode",
				"F4                  Toggle performance testing",
				"",
				"Debug movement temporarily removes room boundaries",
				"and fixed standing height.",
				"",
				"Performance testing disables VSync and displays data",
				"on screen and in the debug console.",
				"",
				"These controls are not required to complete the game."
			}
		}

	} };

	std::vector<Vertex> mesh;

	// Scale manual to fit framebuffer.
	const float uiScale = (std::min)({ static_cast<float>(width) / 1000.0f, static_cast<float>(height) / 640.0f, 1.5f });

	if (page < 0) {

		// Small manual-access reminder on operation menu.
		const float w = 350.0f * uiScale;
		const float h = 36.0f * uiScale;

		const float x = (width - w) * 0.5f;
		const float y = height - h - 16.0f * uiScale;

		frame(mesh, x, y, w, h, width, height);

		letters(
			mesh,
			"[H] OPEN FIELD MANUAL",
			x + 38.0f,
			y + 10.0f * uiScale,
			2.0f * uiScale,
			textBright,
			width,
			height
		);
	}
	else {

		page = std::clamp(page, 0, fieldManualPageCount - 1);

		const ManualPage& currentPage = pages[page];

		const float w = 960.0f * uiScale;
		const float h = 600.0f * uiScale;

		const float x = (width - w) * 0.5f;
		const float y = (height - h) * 0.5f;

		const float textX = x + 38.0f + 12.0f * uiScale;

		const float bodyScale = 2.4f * uiScale;
		const float lineSpacing = 25.0f * uiScale;

		// Use existing communications paper frame.
		frame(mesh, x, y, w, h, width, height);

		// Manual title.
		letters(
			mesh,
			"OPERATOR FIELD MANUAL",
			textX,
			y + 22.0f * uiScale,
			3.6f * uiScale,
			textBright,
			width,
			height
		);

		// Page heading.
		letters(
			mesh,
			currentPage.heading,
			textX,
			y + 65.0f * uiScale,
			2.5f * uiScale,
			textMuted,
			width,
			height
		);

		// Page number.
		letters(
			mesh,
			"PAGE " + std::to_string(page + 1) +
			"/" + std::to_string(fieldManualPageCount),
			x + w - 175.0f * uiScale,
			y + 24.0f * uiScale,
			2.0f * uiScale,
			textMuted,
			width,
			height
		);

		// Heading divider.
		rectangle(
			mesh,
			textX,
			y + 96.0f * uiScale,
			x + w - textX - 30.0f * uiScale,
			2.0f * uiScale,
			panelEdge,
			width,
			height
		);

		// Page contents.
		float lineY = y + 118.0f * uiScale;

		for (const std::string& line : currentPage.lines) {

			letters(
				mesh,
				line,
				textX,
				lineY,
				bodyScale,
				textBright,
				width,
				height
			);

			lineY += lineSpacing;
		}

		// Footer divider.
		rectangle(
			mesh,
			textX,
			y + h - 54.0f * uiScale,
			x + w - textX - 30.0f * uiScale,
			2.0f * uiScale,
			panelEdge,
			width,
			height
		);

		// Navigation instructions.
		letters(
			mesh,
			"[LEFT] PREVIOUS   [RIGHT] NEXT   [H / ESC] CLOSE",
			textX,
			y + h - 35.0f * uiScale,
			2.2f * uiScale,
			textMuted,
			width,
			height
		);


		// Developer signature.
		signatureQuad(
			mesh,
			x + w - 266.0f * uiScale,
			y + h - 44.0f * uiScale,
			uiScale,
			width,
			height
		);

	}

	GLboolean wasDepth = glIsEnabled(GL_DEPTH_TEST);
	GLboolean wasBlend = glIsEnabled(GL_BLEND);

	GLint previousVAO = 0;
	GLint previousBuffer = 0;
	GLint previousProgram = 0;

	GLint previousBlendSrcRGB = 0;
	GLint previousBlendDstRGB = 0;
	GLint previousBlendSrcAlpha = 0;
	GLint previousBlendDstAlpha = 0;

	glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVAO);
	glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
	glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);

	glGetIntegerv(GL_BLEND_SRC_RGB, &previousBlendSrcRGB);
	glGetIntegerv(GL_BLEND_DST_RGB, &previousBlendDstRGB);
	glGetIntegerv(GL_BLEND_SRC_ALPHA, &previousBlendSrcAlpha);
	glGetIntegerv(GL_BLEND_DST_ALPHA, &previousBlendDstAlpha);

	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);

	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	shader.use();

	glBindVertexArray(vao);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);

	glBufferData(
		GL_ARRAY_BUFFER,
		static_cast<GLsizeiptr>(mesh.size() * sizeof(Vertex)),
		mesh.data(),
		GL_STREAM_DRAW
	);

	glDrawArrays(
		GL_TRIANGLES,
		0,
		static_cast<GLsizei>(mesh.size())
	);

	glBindVertexArray(static_cast<GLuint>(previousVAO));
	glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
	glUseProgram(static_cast<GLuint>(previousProgram));

	glBlendFuncSeparate(
		static_cast<GLenum>(previousBlendSrcRGB),
		static_cast<GLenum>(previousBlendDstRGB),
		static_cast<GLenum>(previousBlendSrcAlpha),
		static_cast<GLenum>(previousBlendDstAlpha)
	);

	if (wasDepth) {
		glEnable(GL_DEPTH_TEST);
	}
	else {
		glDisable(GL_DEPTH_TEST);
	}

	if (wasBlend) {
		glEnable(GL_BLEND);
	}
	else {
		glDisable(GL_BLEND);
	}
}
