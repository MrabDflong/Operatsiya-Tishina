#pragma once

#include "MissionCommunications.h"
#include "Shader.h"
#include "PageSlide.h"

#include <glad/glad.h>

#include <cstddef>
#include <deque>
#include <string>
#include <optional>

class MissionGridReport;

enum class OperationEnding {
    None,
    Reported,
    Concealed
};

// Read-only, screen-space communications overlay.
// I toggles history log. Overlay does not use mouse input.
class CommunicationsDisplay {
public:
    CommunicationsDisplay();
    ~CommunicationsDisplay();

    static constexpr int fieldManualPageCount = 8;

    void drawFieldManual(
        const Shader& shader,
        int width,
        int height,
        int page
    ) const;

    CommunicationsDisplay(const CommunicationsDisplay&) = delete;
    CommunicationsDisplay& operator=(const CommunicationsDisplay&) = delete;

    void setDiagnosticsText(const std::string& text) {
        diagnosticsText = text;
    }

    struct PrintUpdate {
        std::optional<CommunicationType> started;
        std::optional<IncomingCommunication> finished;
    };

    void receive(const IncomingCommunication& message);

    PrintUpdate updatePrinting(
        double now,
        double routineDuration,
        double unknownDuration
    );

    void toggleLog(double now);
    void olderPage();
    void newerPage();
    void draw(
        const Shader& shader,
        int framebufferWidth,
        int framebufferHeight,
        double now,
        const MissionGridReport* gridReport = nullptr,
        bool showMainMenu = false,
        bool pausedMenu = false,
        OperationEnding ending = OperationEnding::None
    ) const;

    bool isLogOpen() const {
        return logOpen;
    }

    bool canReceiveNarrative(double now) const {
        return pendingMessages.empty() && !activePrint.has_value() && now >= notificationEndsAt;
    }

private:
    struct Entry {
        std::string sender;
        std::string headline;
        std::string description;
        std::string bearingText;

        CommunicationType type = CommunicationType::BearingReport;

        double printStartedAt = 0.0;
        double printDuration = 0.0;

        std::size_t printedCharacters(double now) const;
    };

    static constexpr double notificationDurationSeconds = 10.0;
    static constexpr double minimumReadingSeconds = 3.0;

    std::string diagnosticsText;

    void beginPrinting(
        const IncomingCommunication& message,
        double now,
        double duration
    );

    std::deque<IncomingCommunication> pendingMessages;
    std::optional<IncomingCommunication> activePrint;

    std::deque<Entry> messages;

    double latestArrival = -1000.0;
    double printEndsAt = -1000.0;
    double notificationEndsAt = -1000.0;

    bool logOpen = false;
    PageSlide logSlide;


    std::size_t lastReadCount = 0;
    std::size_t logPage = 0;

    GLuint vao = 0;
    GLuint vbo = 0;
};
