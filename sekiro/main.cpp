#include <iostream>
#include <regex>
#include "patches.hpp"

static sekiro::Resolution parseResolution(const std::string& text)
{
    std::smatch match;
    if (!std::regex_match(text, match, std::regex(R"((\d{3,5})[xX](\d{3,5}))")))
        throw TCLAP::ArgException("Invalid resolution '" + text + "', it should be like '3440x1440'", "resolution");
    return {std::stoi(match[1]), std::stoi(match[2])};
}

int main(int argc, char* argv[])
{
    TCLAP::CmdLine cmd("Patcher for Sekiro: Shadows Die Twice. Start it before the game, or while it runs", ' ', PATCHERS_VERSION);
    try {
        TCLAP::ValueArg<int> fps("f", "fps", "Set game FPS (between 30 and 300)", false, 60, "int", cmd);
        TCLAP::ValueArg<std::string> resolution("r", "resolution", "Game resolution (WxH), e.g. '3440x1440'", false, "", "string", cmd);
        TCLAP::SwitchArg noCameraReset("c", "no-camera-reset", "Disable camera reset on lock-on when no target", cmd);
        TCLAP::SwitchArg autoloot("a", "autoloot", "Enable autoloot", cmd);
        patcher::CommonArgs common(cmd);
        cmd.parse(argc, argv);

        std::vector<patcher::Feature> features;
        if (fps.isSet()) {
            if (fps.getValue() < 30 || fps.getValue() > 300)
                throw TCLAP::ArgException("FPS must be between 30 and 300", "fps");
            features.push_back(sekiro::fps(fps.getValue()));
        }
        if (resolution.isSet()) features.push_back(sekiro::resolution(parseResolution(resolution.getValue())));
        if (noCameraReset.getValue()) features.push_back(sekiro::noCameraReset());
        if (autoloot.getValue()) features.push_back(sekiro::autoloot());
        return patcher::run(sekiro::EXECUTABLE, features, common.settings());
    } catch (const TCLAP::ArgException& error) {
        std::cerr << error.error() << " (" << error.argId() << ")" << std::endl;
        return 1;
    }
}
