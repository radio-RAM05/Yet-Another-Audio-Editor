#include "Vst3Host.h"

#include "Vst3EditorView.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include "public.sdk/source/vst/hosting/processdata.h"
#include "public.sdk/source/vst/utility/stringconvert.h"
#include "pluginterfaces/base/funknownimpl.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace Hosting = VST3::Hosting;
namespace Vst = Steinberg::Vst;

constexpr std::int32_t blockSize = 512;

void setError(std::string* error, const std::string& message)
{
    if (error != nullptr) {
        *error = message;
    }
}

class ComponentHandler final : public Vst::IComponentHandler
{
public:
    Steinberg::tresult PLUGIN_API beginEdit(Vst::ParamID) override
    {
        return Steinberg::kResultOk;
    }

    Steinberg::tresult PLUGIN_API performEdit(Vst::ParamID, Vst::ParamValue) override
    {
        return Steinberg::kResultOk;
    }

    Steinberg::tresult PLUGIN_API endEdit(Vst::ParamID) override
    {
        return Steinberg::kResultOk;
    }

    Steinberg::tresult PLUGIN_API restartComponent(Steinberg::int32) override
    {
        return Steinberg::kResultOk;
    }

    Steinberg::tresult PLUGIN_API queryInterface(const Steinberg::TUID, void** object) override
    {
        if (object != nullptr) {
            *object = nullptr;
        }
        return Steinberg::kNoInterface;
    }

    Steinberg::uint32 PLUGIN_API addRef() override
    {
        return 1;
    }

    Steinberg::uint32 PLUGIN_API release() override
    {
        return 1;
    }
};

std::vector<std::string> findModulePaths(const std::string& directory)
{
    std::vector<std::string> paths;
    std::error_code error;
    const std::filesystem::path root(directory);
    if (root.extension() == ".vst3" && std::filesystem::exists(root, error)) {
        paths.push_back(root.generic_string());
        return paths;
    }
    if (!std::filesystem::is_directory(root, error)) {
        return paths;
    }

    std::filesystem::recursive_directory_iterator iterator(
        root, std::filesystem::directory_options::skip_permission_denied, error);
    const std::filesystem::recursive_directory_iterator end;
    while (!error && iterator != end) {
        const std::filesystem::path path = iterator->path();
        if (path.extension() == ".vst3") {
            paths.push_back(path.generic_string());
            if (iterator->is_directory(error)) {
                iterator.disable_recursion_pending();
            }
        }
        iterator.increment(error);
    }
    return paths;
}

}

namespace yaee {

struct Vst3Host::Impl
{
    Impl()
        : parameterTransfer(1000)
    {
        processContext = {};
        Vst::PluginContextFactory::instance().setPluginContext(&hostApplication);
    }

    ~Impl()
    {
        unloadPlugin();
        modules.clear();
        Vst::PluginContextFactory::instance().setPluginContext(nullptr);
    }

    std::vector<Vst3PluginInfo> scanPaths(const std::vector<std::string>& paths, std::string* error)
    {
        if (error != nullptr) {
            error->clear();
        }
        if (!component) {
            modules.clear();
        }

        std::vector<Vst3PluginInfo> result;
        std::vector<std::string> errors;
        for (const std::string& path : paths) {
            Hosting::Module::Ptr module;
            const auto existing = modules.find(path);
            if (existing != modules.end()) {
                module = existing->second;
            } else {
                std::string moduleError;
                module = Hosting::Module::create(path, moduleError);
                if (!module) {
                    errors.push_back(path + ": " + moduleError);
                    continue;
                }
                modules.emplace(path, module);
            }

            Hosting::PluginFactory factory = module->getFactory();
            factory.setHostContext(&hostApplication);
            for (const Hosting::ClassInfo& classInfo : factory.classInfos()) {
                if (classInfo.category() != kVstAudioEffectClass) {
                    continue;
                }
                Vst3PluginInfo plugin;
                plugin.modulePath = path;
                plugin.classId = classInfo.ID().toString();
                plugin.name = classInfo.name();
                plugin.vendor = classInfo.vendor();
                plugin.version = classInfo.version();
                plugin.category = classInfo.subCategoriesString();
                result.push_back(std::move(plugin));
            }
        }

        if (error != nullptr && !errors.empty()) {
            std::string message;
            for (const std::string& item : errors) {
                if (!message.empty()) {
                    message += " | ";
                }
                message += item;
            }
            *error = std::move(message);
        }
        return result;
    }

    bool loadPlugin(const Vst3PluginInfo& plugin, std::string* error)
    {
        if (error != nullptr) {
            error->clear();
        }
        unloadPlugin();

        Hosting::Module::Ptr module;
        const auto found = modules.find(plugin.modulePath);
        if (found != modules.end()) {
            module = found->second;
        } else {
            std::string moduleError;
            module = Hosting::Module::create(plugin.modulePath, moduleError);
            if (!module) {
                setError(error, "Impossible de charger le module VST3: " + moduleError);
                return false;
            }
            modules.emplace(plugin.modulePath, module);
        }

        Hosting::PluginFactory factory = module->getFactory();
        factory.setHostContext(&hostApplication);
        Hosting::ClassInfo selectedClass;
        bool foundClass = false;
        for (const Hosting::ClassInfo& classInfo : factory.classInfos()) {
            if (classInfo.category() == kVstAudioEffectClass
                && classInfo.ID().toString() == plugin.classId) {
                selectedClass = classInfo;
                foundClass = true;
                break;
            }
        }
        if (!foundClass) {
            setError(error, "La classe VST3 demandée est introuvable.");
            return false;
        }

        provider = Steinberg::owned(new Vst::PlugProvider(factory, selectedClass, true));
        if (!provider->initialize()) {
            provider.reset();
            setError(error, "L’initialisation du plugin VST3 a échoué.");
            return false;
        }

        component = provider->getComponentPtr();
        controller = provider->getControllerPtr();
        if (!component) {
            provider.reset();
            setError(error, "Le plugin VST3 n’a pas créé de component.");
            return false;
        }
        if (controller) {
            controller->setComponentHandler(&componentHandler);
        }

        loadedPluginInfo = plugin;
        return true;
    }

    void unloadPlugin()
    {
        if (component) {
            Steinberg::FUnknownPtr<Vst::IAudioProcessor> processor(component.get());
            if (processor) {
                processor->setProcessing(false);
            }
            component->setActive(false);
        }
        processData.unprepare();
        inputParameterChanges.clearQueue();
        eventList.clear();
        parameterTransfer.removeChanges();
        controller.reset();
        component.reset();
        provider.reset();
        loadedPluginInfo = {};
    }

    std::vector<Vst3ParameterInfo> parameterInfos() const
    {
        std::vector<Vst3ParameterInfo> result;
        if (!controller) {
            return result;
        }

        const Steinberg::int32 count = controller->getParameterCount();
        for (Steinberg::int32 index = 0; index < count; ++index) {
            Vst::ParameterInfo info{};
            if (controller->getParameterInfo(index, info) != Steinberg::kResultOk) {
                continue;
            }

            Vst3ParameterInfo parameter;
            parameter.id = info.id;
            parameter.title = Vst::StringConvert::convert(info.title, 128);
            parameter.shortTitle = Vst::StringConvert::convert(info.shortTitle, 128);
            parameter.units = Vst::StringConvert::convert(info.units, 128);
            parameter.defaultNormalizedValue = info.defaultNormalizedValue;
            parameter.currentNormalizedValue = controller->getParamNormalized(info.id);
            parameter.stepCount = info.stepCount;
            parameter.readOnly = (info.flags & Vst::ParameterInfo::kIsReadOnly) != 0;
            parameter.hidden = (info.flags & Vst::ParameterInfo::kIsHidden) != 0;

            Vst::String128 text{};
            if (controller->getParamStringByValue(info.id, parameter.currentNormalizedValue, text)
                == Steinberg::kResultOk) {
                parameter.valueText = Vst::StringConvert::convert(text, 128);
            }
            result.push_back(std::move(parameter));
        }
        return result;
    }

    bool process(const AudioBuffer& input, AudioBuffer& output, std::string* error)
    {
        if (error != nullptr) {
            error->clear();
        }
        if (!component) {
            setError(error, "Aucun plugin VST3 n’est chargé.");
            return false;
        }
        if (input.sampleRate() == 0 || input.channels() == 0) {
            setError(error, "Le buffer audio VST3 est invalide.");
            return false;
        }
        if (input.isEmpty()) {
            output = AudioBuffer::silent(input.sampleRate(), input.channels(), 0);
            return true;
        }
        if (component->getBusCount(Vst::kAudio, Vst::kInput) != 1
            || component->getBusCount(Vst::kAudio, Vst::kOutput) != 1) {
            setError(error, "Ce plugin VST3 nécessite une configuration audio non prise en charge.");
            return false;
        }

        Vst::BusInfo inputBus{};
        Vst::BusInfo outputBus{};
        if (component->getBusInfo(Vst::kAudio, Vst::kInput, 0, inputBus) != Steinberg::kResultOk
            || component->getBusInfo(Vst::kAudio, Vst::kOutput, 0, outputBus) != Steinberg::kResultOk
            || inputBus.channelCount < 1 || inputBus.channelCount > 2
            || outputBus.channelCount < 1 || outputBus.channelCount > 2) {
            setError(error, "Seuls les plugins VST3 mono ou stéréo avec une entrée et une sortie sont pris en charge.");
            return false;
        }

        Steinberg::FUnknownPtr<Vst::IAudioProcessor> processor(component.get());
        if (!processor || processor->canProcessSampleSize(Vst::kSample32) != Steinberg::kResultOk) {
            setError(error, "Le plugin VST3 ne prend pas en charge le traitement 32 bits.");
            return false;
        }

        bool active = false;
        bool processing = false;
        auto cleanup = [&] {
            if (processing) {
                processor->setProcessing(false);
            }
            if (active) {
                component->setActive(false);
            }
            processData.unprepare();
        };
        auto fail = [&](const std::string& message) {
            setError(error, message);
            cleanup();
            return false;
        };

        if (component->activateBus(Vst::kAudio, Vst::kInput, 0, true) != Steinberg::kResultOk
            || component->activateBus(Vst::kAudio, Vst::kOutput, 0, true) != Steinberg::kResultOk) {
            return fail("Impossible d’activer les bus audio du plugin VST3.");
        }
        if (!processData.prepare(*component, blockSize, Vst::kSample32)) {
            return fail("Impossible de préparer les buffers du plugin VST3.");
        }

        processData.inputParameterChanges = &inputParameterChanges;
        processData.inputEvents = &eventList;
        processData.processContext = &processContext;
        processData.processMode = Vst::kRealtime;
        processData.symbolicSampleSize = Vst::kSample32;

        Vst::ProcessSetup setup{};
        setup.processMode = Vst::kRealtime;
        setup.symbolicSampleSize = Vst::kSample32;
        setup.maxSamplesPerBlock = blockSize;
        setup.sampleRate = static_cast<Vst::SampleRate>(input.sampleRate());
        if (processor->setupProcessing(setup) != Steinberg::kResultOk) {
            return fail("Le plugin VST3 a refusé la configuration du traitement.");
        }
        if (component->setActive(true) != Steinberg::kResultOk) {
            return fail("Le plugin VST3 n’a pas pu être activé.");
        }
        active = true;
        const Steinberg::tresult processingResult = processor->setProcessing(true);
        if (processingResult != Steinberg::kResultOk && processingResult != Steinberg::kNotImplemented) {
            return fail("Le plugin VST3 n’a pas pu démarrer le traitement.");
        }
        processing = true;

        output = AudioBuffer::silent(input.sampleRate(), input.channels(), input.frameCount());
        processContext.state = Vst::ProcessContext::kPlaying | Vst::ProcessContext::kContTimeValid;
        processContext.sampleRate = input.sampleRate();

        for (std::size_t base = 0; base < input.frameCount(); base += blockSize) {
            const std::size_t frames = std::min<std::size_t>(blockSize, input.frameCount() - base);
            for (std::int32_t channel = 0; channel < inputBus.channelCount; ++channel) {
                Vst::Sample32* destination = processData.inputs[0].channelBuffers32[channel];
                if (inputBus.channelCount == 1 && input.channels() > 1) {
                    for (std::size_t frame = 0; frame < frames; ++frame) {
                        float mixed = 0.0F;
                        for (std::uint16_t inputChannel = 0; inputChannel < input.channels(); ++inputChannel) {
                            mixed += input.sample(base + frame, inputChannel);
                        }
                        destination[frame] = mixed / input.channels();
                    }
                } else {
                    const std::uint16_t sourceChannel = input.channels() == 1
                        ? 0
                        : static_cast<std::uint16_t>(std::min<std::int32_t>(channel, input.channels() - 1));
                    for (std::size_t frame = 0; frame < frames; ++frame) {
                        destination[frame] = input.sample(base + frame, sourceChannel);
                    }
                }
            }
            for (std::int32_t channel = 0; channel < outputBus.channelCount; ++channel) {
                std::fill_n(processData.outputs[0].channelBuffers32[channel], frames, 0.0F);
            }

            processData.numSamples = static_cast<Steinberg::int32>(frames);
            processContext.projectTimeSamples = static_cast<Vst::TSamples>(base);
            processContext.continousTimeSamples = static_cast<Vst::TSamples>(base);
            inputParameterChanges.clearQueue();
            eventList.clear();
            parameterTransfer.transferChangesTo(inputParameterChanges);
            if (processor->process(processData) != Steinberg::kResultOk) {
                return fail("Le plugin VST3 a échoué pendant le traitement audio.");
            }

            for (std::uint16_t channel = 0; channel < input.channels(); ++channel) {
                if (input.channels() == 1 && outputBus.channelCount >= 2) {
                    for (std::size_t frame = 0; frame < frames; ++frame) {
                        const float left = processData.outputs[0].channelBuffers32[0][frame];
                        const float right = processData.outputs[0].channelBuffers32[1][frame];
                        output.setSample(base + frame, 0, (left + right) * 0.5F);
                    }
                    continue;
                }
                const std::int32_t sourceChannel = std::min<std::int32_t>(channel, outputBus.channelCount - 1);
                for (std::size_t frame = 0; frame < frames; ++frame) {
                    const float value = processData.outputs[0].channelBuffers32[sourceChannel][frame];
                    output.setSample(base + frame, channel, value);
                }
            }
            inputParameterChanges.clearQueue();
            eventList.clear();
        }

        cleanup();
        return true;
    }

    Vst::HostApplication hostApplication;
    ComponentHandler componentHandler;
    std::map<std::string, Hosting::Module::Ptr> modules;
    Steinberg::IPtr<Vst::PlugProvider> provider;
    Steinberg::IPtr<Vst::IComponent> component;
    Steinberg::IPtr<Vst::IEditController> controller;
    Vst::HostProcessData processData;
    Vst::ParameterChanges inputParameterChanges;
    Vst::ParameterChangeTransfer parameterTransfer;
    Vst::EventList eventList;
    Vst::ProcessContext processContext{};
    Vst3PluginInfo loadedPluginInfo;
    mutable std::mutex mutex;
};

Vst3Host::Vst3Host()
    : impl_(std::make_unique<Impl>())
{
}

Vst3Host::~Vst3Host() = default;

std::vector<Vst3PluginInfo> Vst3Host::scanDefault(std::string* error)
{
    std::lock_guard<std::mutex> lock(impl_->mutex);
    try {
        return impl_->scanPaths(Hosting::Module::getModulePaths(), error);
    } catch (const std::exception& exception) {
        setError(error, exception.what());
        return {};
    }
}

std::vector<Vst3PluginInfo> Vst3Host::scanDirectory(const std::string& directory, std::string* error)
{
    std::lock_guard<std::mutex> lock(impl_->mutex);
    try {
        return impl_->scanPaths(findModulePaths(directory), error);
    } catch (const std::exception& exception) {
        setError(error, exception.what());
        return {};
    }
}

bool Vst3Host::load(const Vst3PluginInfo& plugin, std::string* error)
{
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->loadPlugin(plugin, error);
}

void Vst3Host::unload()
{
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->unloadPlugin();
}

bool Vst3Host::isLoaded() const
{
    std::unique_lock<std::mutex> lock(impl_->mutex, std::try_to_lock);
    return lock.owns_lock() && impl_->component != nullptr;
}

Vst3PluginInfo Vst3Host::loadedPlugin() const
{
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->loadedPluginInfo;
}

std::vector<Vst3ParameterInfo> Vst3Host::parameters() const
{
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->parameterInfos();
}

std::shared_ptr<Vst3EditorView> Vst3Host::createEditorView(std::string* error)
{
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (error != nullptr) {
        error->clear();
    }
    if (!impl_->controller) {
        setError(error, "Chargez d’abord un plugin VST3 avec un contrôleur.");
        return nullptr;
    }
    return std::make_shared<Vst3EditorView>(impl_->controller.get(), error);
}

bool Vst3Host::setParameter(std::uint32_t id, double normalizedValue, std::string* error)
{
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (error != nullptr) {
        error->clear();
    }
    if (!impl_->controller) {
        setError(error, "Le plugin VST3 ne fournit pas de contrôleur de paramètres.");
        return false;
    }
    const double value = std::clamp(normalizedValue, 0.0, 1.0);
    if (impl_->controller->setParamNormalized(id, value) != Steinberg::kResultOk) {
        setError(error, "Le plugin VST3 a refusé la valeur du paramètre.");
        return false;
    }
    impl_->parameterTransfer.addChange(id, value, 0);
    return true;
}

bool Vst3Host::processAudio(const AudioBuffer& input, AudioBuffer& output, std::string* error)
{
    std::lock_guard<std::mutex> lock(impl_->mutex);
    try {
        return impl_->process(input, output, error);
    } catch (const std::exception& exception) {
        setError(error, exception.what());
        return false;
    }
}

}
