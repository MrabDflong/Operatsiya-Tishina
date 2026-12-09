#pragma once

#include "MissionCommunications.h"
#include "Shader.h"
#include "PageSlide.h"

#include <glad/glad.h>

#include <cstddef>
#include <deque>
#include <string>

class MissionGridReport;

// Read-only, screen-space communications overlay.
// I toggles history log. Overlay does not use mouse input.
class CommunicationsDisplay {
public:
    CommunicationsDisplay();
    ~CommunicationsDisplay();

    CommunicationsDisplay(const CommunicationsDisplay&) = delete;
    CommunicationsDisplay& operator=(const CommunicationsDisplay&) = delete;

    void receive(const IncomingCommunication& message, double now);
    void toggleLog(double now);
    void olderPage();
    void newerPage();
    void draw(const Shader& shader, int framebufferWidth, int framebufferHeight, double now, const MissionGridReport* gridReport = nullptr) const;

    bool isLogOpen() const {
        return logOpen;
    }

private:
    struct Entry {
        std::string sender;
        std::string headline;
        std::string description;
        std::string bearingText;
    };

    std::deque<Entry> messages;
    double latestArrival = -1000.0;
    bool logOpen = false;
    PageSlide logSlide;


    std::size_t lastReadCount = 0;
    std::size_t logPage = 0;

    GLuint vao = 0;
    GLuint vbo = 0;
};
