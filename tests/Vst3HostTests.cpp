#include "vst/Vst3Host.h"

#include <cassert>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

int main()
{
    yaee::Vst3Host host;
    assert(!host.isLoaded());

    std::string error;
    const yaee::AudioBuffer input = yaee::AudioBuffer::silent(44100, 2, 16);
    yaee::AudioBuffer output;
    assert(!host.processAudio(input, output, &error));
    assert(!error.empty());

    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() / "yaee-vst3-empty-tests";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    auto plugins = host.scanDirectory(directory.string(), &error);
    assert(plugins.empty());
    host.unload();
    std::filesystem::remove_all(directory);

    const char* pluginDirectory = std::getenv("YAEE_VST3_TEST_PLUGIN");
    if (pluginDirectory == nullptr) {
        return 0;
    }

    plugins = host.scanDirectory(pluginDirectory, &error);
    assert(!plugins.empty());
    yaee::Vst3PluginInfo selected;
    bool found = false;
    for (const yaee::Vst3PluginInfo& plugin : plugins) {
        if (plugin.name == "AGain Sample Accurate") {
            selected = plugin;
            found = true;
            break;
        }
    }
    assert(found);
    assert(host.load(selected, &error));
    assert(host.isLoaded());
    const auto bundledPlugins = host.scanDirectory(selected.modulePath, &error);
    assert(!bundledPlugins.empty());
    assert(host.isLoaded());
    assert(host.loadedPlugin().classId == selected.classId);

    const auto parameters = host.parameters();
    assert(!parameters.empty());
    bool foundGain = false;
    for (const yaee::Vst3ParameterInfo& parameter : parameters) {
        if (parameter.title == "Gain") {
            foundGain = true;
            assert(host.setParameter(parameter.id, 0.5, &error));
        }
    }
    assert(foundGain);

    std::vector<float> samples(2048 * 2, 0.25F);
    const yaee::AudioBuffer stereo(44100, 2, samples);
    if (!host.processAudio(stereo, output, &error)) {
        std::cerr << error << std::endl;
        return 1;
    }
    assert(output.frameCount() == stereo.frameCount());
    assert(output.channels() == stereo.channels());
    assert(std::abs(output.sample(0, 0) - 0.125F) < 0.001F);
    for (float sample : output.samples()) {
        assert(std::isfinite(sample));
    }

    const yaee::AudioBuffer mono(44100, 1, std::vector<float>(1024, 0.25F));
    assert(host.processAudio(mono, output, &error));
    assert(output.channels() == 1);
    assert(std::abs(output.sample(0, 0) - 0.125F) < 0.001F);

    host.unload();
    assert(!host.isLoaded());
    return 0;
}
