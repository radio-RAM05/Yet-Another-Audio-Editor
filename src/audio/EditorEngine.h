#pragma once

#include "AudioBuffer.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace yaee {

class EditorEngine
{
public:
    bool loadWav(const std::string& path, std::string* error = nullptr);
    bool saveWav(const std::string& path, std::string* error = nullptr) const;
    bool loadMp3(const std::string& path, std::string* error = nullptr);
    bool saveMp3(const std::string& path, std::string* error = nullptr) const;

    void setBuffer(AudioBuffer buffer);
    void replaceBuffer(AudioBuffer buffer);
    const AudioBuffer& buffer() const;
    AudioBuffer takeBuffer();
    bool hasBuffer() const;
    bool hasClipboard() const;

    void setSelection(std::size_t start, std::size_t end);
    void setCursor(std::size_t position);
    void clearSelection();
    bool hasSelection() const;
    std::pair<std::size_t, std::size_t> selection() const;
    std::size_t cursor() const;

    void cut();
    void copy();
    void paste();
    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;

    void fadeIn();
    void fadeOut();
    void normalize(float targetDb = -3.0F);

private:
    struct Snapshot
    {
        AudioBuffer buffer;
        std::size_t selectionStart;
        std::size_t selectionEnd;
        std::size_t cursor;
    };

    Snapshot snapshot() const;
    void pushUndo();
    void restore(const Snapshot& snapshot);
    void applyFade(bool fadeIn);

    AudioBuffer buffer_;
    AudioBuffer clipboard_;
    std::vector<Snapshot> undoStack_;
    std::vector<Snapshot> redoStack_;
    std::size_t selectionStart_ = 0;
    std::size_t selectionEnd_ = 0;
    std::size_t cursor_ = 0;
};

}
