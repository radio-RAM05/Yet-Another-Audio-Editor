#pragma once

#include "audio/AudioBuffer.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace yaee {

class Vst3EditorView;

struct Vst3PluginInfo
{
    std::string modulePath;
    std::string classId;
    std::string name;
    std::string vendor;
    std::string version;
    std::string category;
};

struct Vst3ParameterInfo
{
    std::uint32_t id = 0;
    std::string title;
    std::string shortTitle;
    std::string units;
    std::string valueText;
    double defaultNormalizedValue = 0.0;
    double currentNormalizedValue = 0.0;
    int stepCount = 0;
    bool readOnly = false;
    bool hidden = false;
};

class Vst3Host
{
public:
    Vst3Host();
    ~Vst3Host();

    Vst3Host(const Vst3Host&) = delete;
    Vst3Host& operator=(const Vst3Host&) = delete;

    std::vector<Vst3PluginInfo> scanDefault(std::string* error = nullptr);
    std::vector<Vst3PluginInfo> scanDirectory(const std::string& directory, std::string* error = nullptr);
    bool load(const Vst3PluginInfo& plugin, std::string* error = nullptr);
    void unload();
    bool isLoaded() const;
    Vst3PluginInfo loadedPlugin() const;
    std::vector<Vst3ParameterInfo> parameters() const;
    std::shared_ptr<Vst3EditorView> createEditorView(std::string* error = nullptr);
    bool setParameter(std::uint32_t id, double normalizedValue, std::string* error = nullptr);
    bool processAudio(const AudioBuffer& input, AudioBuffer& output, std::string* error = nullptr);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
