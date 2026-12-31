#include "Vst3EditorView.h"

#include "pluginterfaces/base/funknownimpl.h"

#include <utility>

namespace {

void setEditorError(std::string* error, const std::string& message)
{
    if (error != nullptr) {
        *error = message;
    }
}

}

namespace yaee {

Vst3EditorView::Vst3EditorView(Steinberg::Vst::IEditController* controller, std::string* error)
    : controller_(controller)
{
    if (error != nullptr) {
        error->clear();
    }
    if (!controller_) {
        setEditorError(error, "Le plugin VST3 ne fournit pas de contrôleur d’éditeur.");
        return;
    }

    Steinberg::IPlugView* rawView = controller_->createView(Steinberg::Vst::ViewType::kEditor);
    if (rawView == nullptr) {
        setEditorError(error, "Ce plugin VST3 ne fournit pas d’interface graphique.");
        return;
    }
    view_ = Steinberg::owned(rawView);
    view_->setFrame(this);
}

Vst3EditorView::~Vst3EditorView()
{
    detach();
    view_.reset();
    controller_.reset();
}

bool Vst3EditorView::isValid() const
{
    return view_ != nullptr;
}

bool Vst3EditorView::isAttached() const
{
    return attached_;
}

bool Vst3EditorView::attach(void* parent, const std::string& platformType, std::string* error)
{
    if (error != nullptr) {
        error->clear();
    }
    if (!view_) {
        setEditorError(error, "La vue du plugin VST3 n’est pas disponible.");
        return false;
    }
    if (attached_) {
        return true;
    }
    if (parent == nullptr) {
        setEditorError(error, "La fenêtre native du plugin VST3 est invalide.");
        return false;
    }
    if (view_->isPlatformTypeSupported(platformType.c_str()) != Steinberg::kResultTrue) {
        setEditorError(error, "Le plugin VST3 ne prend pas en charge ce type de fenêtre native.");
        return false;
    }

    view_->setFrame(this);
    if (view_->attached(parent, platformType.c_str()) != Steinberg::kResultTrue) {
        setEditorError(error, "L’attachement de l’interface VST3 a échoué.");
        return false;
    }
    attached_ = true;
    return true;
}

void Vst3EditorView::detach()
{
    if (!view_) {
        return;
    }
    view_->setFrame(nullptr);
    if (attached_) {
        view_->removed();
        attached_ = false;
    }
}

bool Vst3EditorView::canResize() const
{
    return view_ && view_->canResize() == Steinberg::kResultTrue;
}

bool Vst3EditorView::size(int& width, int& height) const
{
    if (!view_) {
        return false;
    }
    Steinberg::ViewRect rect{};
    if (view_->getSize(&rect) != Steinberg::kResultTrue) {
        return false;
    }
    width = rect.getWidth();
    height = rect.getHeight();
    return true;
}

bool Vst3EditorView::resize(int width, int height, std::string* error)
{
    if (error != nullptr) {
        error->clear();
    }
    if (!view_ || !attached_ || width <= 0 || height <= 0) {
        setEditorError(error, "La vue VST3 ne peut pas être redimensionnée.");
        return false;
    }
    if (resizeInProgress_) {
        return true;
    }

    Steinberg::ViewRect rect{};
    if (view_->getSize(&rect) == Steinberg::kResultTrue) {
        rect.right = rect.left + width;
        rect.bottom = rect.top + height;
    } else {
        rect = Steinberg::ViewRect(0, 0, width, height);
    }
    if (view_->onSize(&rect) != Steinberg::kResultTrue) {
        setEditorError(error, "Le plugin VST3 a refusé le redimensionnement.");
        return false;
    }
    return true;
}

void Vst3EditorView::setResizeHandler(std::function<void(int, int)> handler)
{
    resizeHandler_ = std::move(handler);
}

std::string Vst3EditorView::nativePlatformType()
{
#if defined(_WIN32)
    return Steinberg::kPlatformTypeHWND;
#elif defined(__APPLE__)
    return Steinberg::kPlatformTypeNSView;
#else
    return Steinberg::kPlatformTypeX11EmbedWindowID;
#endif
}

Steinberg::tresult PLUGIN_API Vst3EditorView::resizeView(Steinberg::IPlugView* view,
                                                          Steinberg::ViewRect* newSize)
{
    if (view == nullptr || newSize == nullptr || view != view_.get()) {
        return Steinberg::kInvalidArgument;
    }
    if (resizeInProgress_) {
        return Steinberg::kResultFalse;
    }

    const int width = newSize->getWidth();
    const int height = newSize->getHeight();
    if (width <= 0 || height <= 0) {
        return Steinberg::kInvalidArgument;
    }

    resizeInProgress_ = true;
    if (resizeHandler_) {
        resizeHandler_(width, height);
    }

    Steinberg::ViewRect current{};
    bool sizeChanged = true;
    if (view_->getSize(&current) == Steinberg::kResultTrue) {
        sizeChanged = current.left != newSize->left || current.top != newSize->top
            || current.right != newSize->right || current.bottom != newSize->bottom;
    }
    if (sizeChanged) {
        view_->onSize(newSize);
    }
    resizeInProgress_ = false;
    return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API Vst3EditorView::queryInterface(const Steinberg::TUID iid, void** object)
{
    if (object == nullptr) {
        return Steinberg::kInvalidArgument;
    }
    if (Steinberg::FUnknownPrivate::iidEqual(iid, Steinberg::IPlugFrame::iid)
        || Steinberg::FUnknownPrivate::iidEqual(iid, Steinberg::FUnknown::iid)) {
        *object = this;
        addRef();
        return Steinberg::kResultTrue;
    }
    *object = nullptr;
    return Steinberg::kNoInterface;
}

Steinberg::uint32 PLUGIN_API Vst3EditorView::addRef()
{
    return 1;
}

Steinberg::uint32 PLUGIN_API Vst3EditorView::release()
{
    return 1;
}

}
