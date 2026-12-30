#pragma once

#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"

#include <functional>
#include <string>

namespace yaee {

class Vst3EditorView : public Steinberg::IPlugFrame
{
public:
    explicit Vst3EditorView(Steinberg::Vst::IEditController* controller, std::string* error = nullptr);
    ~Vst3EditorView();

    Vst3EditorView(const Vst3EditorView&) = delete;
    Vst3EditorView& operator=(const Vst3EditorView&) = delete;

    bool isValid() const;
    bool isAttached() const;
    bool attach(void* parent, const std::string& platformType, std::string* error = nullptr);
    void detach();
    bool canResize() const;
    bool size(int& width, int& height) const;
    bool resize(int width, int height, std::string* error = nullptr);
    void setResizeHandler(std::function<void(int, int)> handler);
    static std::string nativePlatformType();

    Steinberg::tresult PLUGIN_API resizeView(Steinberg::IPlugView* view,
                                              Steinberg::ViewRect* newSize) override;
    Steinberg::tresult PLUGIN_API queryInterface(const Steinberg::TUID iid, void** object) override;
    Steinberg::uint32 PLUGIN_API addRef() override;
    Steinberg::uint32 PLUGIN_API release() override;

private:
    Steinberg::IPtr<Steinberg::Vst::IEditController> controller_;
    Steinberg::IPtr<Steinberg::IPlugView> view_;
    std::function<void(int, int)> resizeHandler_;
    bool attached_ = false;
    bool resizeInProgress_ = false;
};

}
