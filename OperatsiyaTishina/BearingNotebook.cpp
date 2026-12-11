#include "BearingNotebook.h"

#include "Shader.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace {
    constexpr int textureWidth = 640;
    constexpr int textureHeight = 780;

    using Glyph = std::array<std::uint8_t, 7>;

    // 5x7 bitmap characters used by notebook. Each bit describes one lit pixel of a character.
    Glyph characterGlyph(char character) {
        switch (character) {
        case 'A': return { 14,17,17,31,17,17,17 };
        case 'B': return { 30,17,17,30,17,17,30 };
        case 'C': return { 15,16,16,16,16,16,15 };
        case 'D': return { 30,17,17,17,17,17,30 };
        case 'E': return { 31,16,16,30,16,16,31 };
        case 'F': return { 31,16,16,30,16,16,16 };
        case 'G': return { 15,16,16,23,17,17,15 };
        case 'H': return { 17,17,17,31,17,17,17 };
        case 'I': return { 14,4,4,4,4,4,14 };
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
        case '-': return { 0,0,0,31,0,0,0 };
        case '+': return { 0,4,4,31,4,4,0 };
        case '/': return { 1,2,2,4,8,8,16 };
        case '[': return { 14,8,8,8,8,8,14 };
        case ']': return { 14,2,2,2,2,2,14 };
        default:  return { 0,0,0,0,0,0,0 };
        }
    }
}

BearingNotebook::BearingNotebook() {
    glGenTextures(1, &texture);

    glBindTexture(GL_TEXTURE_2D, texture);

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_LINEAR
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_CLAMP_TO_EDGE
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_CLAMP_TO_EDGE
    );

    glBindTexture(GL_TEXTURE_2D, 0);

    const float vertices[] = {
        // Position         UV
         0.12f,  0.89f,     0.0f, 0.0f,
         0.12f, -0.89f,     0.0f, 1.0f,
         0.94f,  0.89f,     1.0f, 0.0f,
         0.94f, -0.89f,     1.0f, 1.0f
    };

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(vertices),
        vertices,
        GL_STATIC_DRAW
    );

    glVertexAttribPointer(
        0,
        2,
        GL_FLOAT,
        GL_FALSE,
        sizeof(float) * 4,
        nullptr
    );

    glEnableVertexAttribArray(0);

    glVertexAttribPointer(
        1,
        2,
        GL_FLOAT,
        GL_FALSE,
        sizeof(float) * 4,
        reinterpret_cast<void*>(sizeof(float) * 2)
    );

    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

BearingNotebook::~BearingNotebook() {
    if (vbo != 0) {
        glDeleteBuffers(1, &vbo);
    }

    if (vao != 0) {
        glDeleteVertexArrays(1, &vao);
    }

    if (texture != 0) {
        glDeleteTextures(1, &texture);
    }
}

void BearingNotebook::update(const std::vector<IntelligenceCapture>& captures, std::size_t page) {
    std::vector<unsigned char> pixels(textureWidth * textureHeight * 3, 0);

    // Rectangle.
    auto rectangle = [&](int x, int y, int width, int height,
        unsigned char red,
        unsigned char green,
        unsigned char blue) {
            int left = (std::max)(0, x);
            int right = (std::min)(textureWidth, x + width);

            int top = (std::max)(0, y);
            int bottom = (std::min)(textureHeight, y + height);

            for (int py = top; py < bottom; ++py) {
                for (int px = left; px < right; ++px) {
                    std::size_t index = static_cast<std::size_t>((py * textureWidth + px) * 3);

                    pixels[index] = red;
                    pixels[index + 1] = green;
                    pixels[index + 2] = blue;
                }
            }
    };

    // Draw text.
    auto text = [&](int x, int y, const std::string& value,
        int pixelSize,
        unsigned char red,
        unsigned char green,
        unsigned char blue) {
            int cursorX = x;

            for (char character : value) {
                unsigned char code = static_cast<unsigned char>(character);

                Glyph glyph = characterGlyph(static_cast<char>(std::toupper(code)));

                for (int row = 0; row < 7; ++row) {
                    for (int column = 0; column < 5; ++column) {
                        if ((glyph[row] & (1u << (4 - column))) != 0) {
                            rectangle(
                                cursorX + column * pixelSize,
                                y + row * pixelSize,
                                pixelSize,
                                pixelSize,
                                red,
                                green,
                                blue
                            );
                        }
                    }
                }

                cursorX += pixelSize * 6;
            }
    };


    rectangle(
        0, 0, textureWidth, textureHeight,
        225, 207, 165
    );

    // Border & header.
    rectangle(12, 12, 616, 3, 83, 61, 43);
    rectangle(12, 765, 616, 3, 83, 61, 43);
    rectangle(12, 12, 3, 756, 83, 61, 43);
    rectangle(625, 12, 3, 756, 83, 61, 43);

    text(
        35, 38, "SIGNAL MEASUREMENT LOG",
        4, 61, 47, 34
    );

    text(
        36, 90, "CAPTURE WITH [B]",
        2, 95, 74, 51
    );

    rectangle(32, 126, 576, 2, 112, 88, 59);

    // Page information.
    std::size_t firstFromEnd = page * entriesPerPage;

    std::size_t total = captures.size();

    std::size_t available = total > firstFromEnd ? total - firstFromEnd : 0;

    std::size_t visible = (std::min)(entriesPerPage, available);

    std::size_t pageCount = total == 0 ? 1 : (total + entriesPerPage - 1) / entriesPerPage;

    text(
        35, 141,
        "RECORDS: " + std::to_string(total) +
        "   PAGE " + std::to_string(page + 1) +
        "/" + std::to_string(pageCount),
        2, 95, 74, 51
    );

    if (visible == 0) {
        text(
            55, 247, "NO MEASUREMENTS RECORDED",
            3, 76, 62, 47
        );
    }

    // Show most recent measurements first.
    for (std::size_t i = 0; i < visible; ++i) {
        std::size_t captureIndex = total - 1 - firstFromEnd - i;

        const IntelligenceCapture& record = captures[captureIndex];

        int y = 188 + static_cast<int>(i) * 68;

        rectangle(34, y - 11, 560, 1, 172, 150, 112);

        std::ostringstream heading;
        std::ostringstream measurement;


        std::visit([&](const auto& capture) {
            using CaptureType = std::decay_t<decltype(capture)>;

            heading
                << std::setfill('0')
                << std::setw(2)
                << captureIndex + 1
                << "  M-"
                << std::setw(2)
                << capture.missionNumber
                << "  RP-"
                << std::setw(2)
                << capture.postNumber
                << "  "
                << capture.transmissionFrequencyKHz
                << " KHZ";

            measurement
                << std::fixed
                << std::setprecision(1)
                << "E " << capture.observerEast
                << " N " << capture.observerNorth
                << "   ";

            if constexpr (std::is_same_v<CaptureType, BearingCapture>) {
                measurement
                    << std::setfill('0')
                    << std::setw(5)
                    << capture.bearingDegrees
                    << " +/- "
                    << capture.uncertaintyDegrees
                    << " DEG";
            }
            else if constexpr (std::is_same_v<CaptureType, DistanceCapture>) {
                measurement
                    << "DIST "
                    << capture.distanceKm
                    << " +/- "
                    << capture.uncertaintyKm
                    << " KM";
            }

        }, record);

        text(
            47, y, heading.str(),
            3, 61, 47, 34
        );

        text(
            65, y + 29, measurement.str(),
            2, 81, 64, 46
        );
    }

    rectangle(32, 716, 576, 2, 112, 88, 59);

    text(
        35, 732, "L CLOSE   [ OLDER   ] NEWER",
        2, 78, 60, 42
    );

    glBindTexture(GL_TEXTURE_2D, texture);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGB,
        textureWidth,
        textureHeight,
        0,
        GL_RGB,
        GL_UNSIGNED_BYTE,
        pixels.data()
    );

    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    glBindTexture(GL_TEXTURE_2D, 0);
}

void BearingNotebook::draw(const Shader& shader) const {
    shader.use();
    shader.setInt("uNotebook", 0);

    // Render as overlay.
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);

    glBindVertexArray(vao);

    glDrawArrays(
        GL_TRIANGLE_STRIP,
        0,
        4
    );

    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);

    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}
