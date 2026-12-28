// The patterns and patches are from SekiroFpsUnlockAndMore by uberhalit and sekirofpsunlock by Ilya Trukhanov (Lahvuun),
// see THIRD_PARTY.md for their licenses. The addresses in the comments are from version 1.5 or 1.6 of the game
#pragma once

#include <array>
#include <cmath>
#include <format>
#include <string>
#include "patcher.hpp"

namespace sekiro {
    using patcher::Feature;
    using patcher::Image;
    using patcher::Mismatch;
    using patcher::Write;

    const std::string EXECUTABLE = "sekiro.exe";

    struct Resolution {
        int32_t width;
        int32_t height;
    };

    /**
     * The game only works well with values from this table, and nobody knows how it is calculated.
     * It should be about half of the frame rate
     */
    inline float speedFix(int fps)
    {
        static constexpr std::array TABLE = {
            15.0f, 16.0f, 16.6667f, 18.0f, 18.6875f, 18.8516f, 20.0f, 24.0f, 25.0f, 27.5f, 30.0f, 32.0f, 38.5f, 40.0f,
            48.0f, 49.5f, 50.0f, 57.2958f, 60.0f, 64.0f, 66.75f, 67.0f, 78.8438f, 80.0f, 84.0f, 90.0f, 93.8f, 100.0f,
            120.0f, 127.0f, 128.0f, 130.0f, 140.0f, 144.0f, 150.0f,
        };
        float closest = 30.0f;
        for (float value : TABLE)
            if (std::abs(fps / 2.0f - value) < std::abs(fps / 2.0f - closest)) closest = value;
        return closest;
    }

    /** Both are plain numbers without anything around them to check, so check that they make sense */
    inline void expectBetween(const Image& image, uintptr_t address, float low, float high)
    {
        const float value = image.read<float>(address);
        if (!(value >= low && value <= high)) throw Mismatch(std::format("the current value is {}", value));
    }

    inline Feature fps(int fps)
    {
        return {std::format("FPS to {}", fps), [fps](const Image& image) {
            // 141161FCD | C743 18 8988883C | mov dword ptr [rbx+18],3C888889 | seconds for each frame
            // 141161FD4 | 4C:89AB 70020000 | mov qword ptr [rbx+270],r13
            const uintptr_t frameTime = image.find(".text", "C7 43 ?? ?? ?? ?? ?? 4C 89 AB") + 3;
            expectBetween(image, frameTime, 1 / 301.0f, 1 / 19.0f);

            // 1407D4F3D | F3:0F58D0          | addss xmm2,xmm0
            // 1407D4F41 | 0FC6D2 00          | shufps xmm2,xmm2,0
            // 1407D4F45 | 0F51C2             | sqrtps xmm0,xmm2
            // 1407D4F48 | F3:0F5905 E8409202 | mulss xmm0,dword ptr [1430F9038] | speed that goes with the frame rate
            // 1407D4F50 | 0F2FF8             | comiss xmm7,xmm0
            const uintptr_t speed = image.follow(
                image.find(".text", "F3 0F 58 ?? 0F C6 ?? 00 0F 51 ?? F3 0F 59 ?? ?? ?? ?? ?? 0F 2F") + 15);
            expectBetween(image, speed, 14, 151);

            return std::vector<Write>{{frameTime, 1.0f / fps}, {speed, speedFix(fps)}};
        }};
    }

    inline Feature resolution(Resolution resolution)
    {
        return {std::format("Resolution to {}x{}", resolution.width, resolution.height), [resolution](const Image& image) {
            // A list of all resolutions, as width and height. Replace 1920x1080, or 1280x720 for small ones
            const uintptr_t entry = image.find(".data", resolution.width < 1920
                ? "00 05 00 00 D0 02 00 00 A0 05 00 00 2A 03 00 00"
                : "80 07 00 00 38 04 00 00 00 08 00 00 80 04 00 00");

            // Always skip the scaling to 16:9
            // 140129678 | 85C9               | test ecx,ecx
            // 14012967A | 74 47              | je sekiro.1401296C3
            // 14012967C | 47:8B94C7 1C020000 | mov r10d,dword ptr [r15+r8*8+21C]
            // 140129684 | 45:85D2            | test r10d,r10d
            // 140129687 | 74 3A              | je sekiro.1401296C3
            const uintptr_t scaling = image.find(".text", "85 C9 74 ?? 47 8B ?? ?? ?? ?? ?? ?? 45 ?? ?? 74");

            return std::vector<Write>{{entry, resolution}, {scaling, "90 90 EB"}}; // nop; nop; jmp
        }};
    }

    /** The camera moves to the center when locking on without a target */
    inline Feature noCameraReset()
    {
        return {"No camera reset", [](const Image& image) {
            // 14073ADF7 | C686 A3020000 01   | mov byte ptr [rsi+2A3],1 | needs a reset
            // 14073ADFE | F3:0F108E B4020000 | movss xmm1,dword ptr [rsi+2B4]
            const uintptr_t reset = image.find(".text", "C6 86 ?? ?? 00 00 ?? F3 0F 10 8E ?? ?? 00 00");
            return std::vector<Write>{{reset + 6, "00"}};
        }};
    }

    /** Act as if the button to pick up loot is always pressed */
    inline Feature autoloot()
    {
        return {"Autoloot", [](const Image& image) {
            // 140910D14 | C685 30010000 01 | mov byte ptr [rbp+130],1
            // 140910D1B | B0 01            | mov al,1 | pick up
            // 140910D1D | EB 09            | jmp sekiro.140910D28
            // 140910D1F | C685 30010000 00 | mov byte ptr [rbp+130],0
            // 140910D26 | 32C0             | xor al,al | don't
            const uintptr_t loot = image.find(".text", "C6 85 ?? ?? ?? ?? ?? B0 01 EB ?? C6 85 ?? ?? ?? ?? ?? 32 C0");
            return std::vector<Write>{{loot + 18, "B0 01"}}; // mov al,1
        }};
    }
}
