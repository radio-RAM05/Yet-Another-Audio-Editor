#include "EditorEngine.h"

#include "Mp3File.h"
#include "WavFile.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace yaee {

bool EditorEngine::loadWav(const std::string& path, std::string* error)
{
    try {
        setBuffer(WavFile::load(path));
        if (error != nullptr) {
            error->clear();
        }
        return true;
    } catch (const std::exception& exception) {
        if (error != nullptr) {
            *error = exception.what();
        }
        return false;
    }
}

bool EditorEngine::saveWav(const std::string& path, std::string* error) const
{
    try {
        WavFile::save(path, buffer_);
        if (error != nullptr) {
            error->clear();
        }
        return true;
    } catch (const std::exception& exception) {
        if (error != nullptr) {
            *error = exception.what();
        }
        return false;
    }
}

bool EditorEngine::loadMp3(const std::string& path, std::string* error)
{
#ifdef YAEE_HAS_MP3
    try {
        setBuffer(Mp3File::load(path));
        if (error != nullptr) {
            error->clear();
        }
        return true;
    } catch (const std::exception& exception) {
        if (error != nullptr) {
            *error = exception.what();
        }
        return false;
    }
#else
    static_cast<void>(path);
    if (error != nullptr) {
        *error = "MP3 support is not compiled in.";
    }
    return false;
#endif
}

bool EditorEngine::saveMp3(const std::string& path, std::string* error) const
{
#ifdef YAEE_HAS_MP3
    try {
        Mp3File::save(path, buffer_);
        if (error != nullptr) {
            error->clear();
        }
        return true;
    } catch (const std::exception& exception) {
        if (error != nullptr) {
            *error = exception.what();
        }
        return false;
    }
#else
    static_cast<void>(path);
    if (error != nullptr) {
        *error = "MP3 support is not compiled in.";
    }
    return false;
#endif
}

void EditorEngine::setBuffer(AudioBuffer buffer)
{
    buffer_ = std::move(buffer);
    clipboard_ = AudioBuffer();
    undoStack_.clear();
    redoStack_.clear();
    selectionStart_ = 0;
    selectionEnd_ = 0;
    cursor_ = 0;
}

void EditorEngine::replaceBuffer(AudioBuffer buffer)
{
    if (!hasBuffer()) {
        setBuffer(std::move(buffer));
        return;
    }
    pushUndo();
    buffer_ = std::move(buffer);
    selectionStart_ = 0;
    selectionEnd_ = 0;
    cursor_ = 0;
}

const AudioBuffer& EditorEngine::buffer() const
{
    return buffer_;
}

AudioBuffer EditorEngine::takeBuffer()
{
    return std::move(buffer_);
}

bool EditorEngine::hasBuffer() const
{
    return buffer_.channels() != 0;
}

bool EditorEngine::hasClipboard() const
{
    return clipboard_.channels() != 0 && !clipboard_.isEmpty();
}

void EditorEngine::setSelection(std::size_t start, std::size_t end)
{
    if (!hasBuffer()) {
        return;
    }
    const std::size_t frameCount = buffer_.frameCount();
    start = std::min(start, frameCount);
    end = std::min(end, frameCount);
    if (start > end) {
        std::swap(start, end);
    }
    selectionStart_ = start;
    selectionEnd_ = end;
    cursor_ = end;
}

void EditorEngine::setCursor(std::size_t position)
{
    if (!hasBuffer()) {
        return;
    }
    cursor_ = std::min(position, buffer_.frameCount());
    clearSelection();
}

void EditorEngine::clearSelection()
{
    if (hasBuffer()) {
        cursor_ = std::min(cursor_, buffer_.frameCount());
    }
    selectionStart_ = cursor_;
    selectionEnd_ = cursor_;
}

bool EditorEngine::hasSelection() const
{
    return hasBuffer() && selectionEnd_ > selectionStart_;
}

std::pair<std::size_t, std::size_t> EditorEngine::selection() const
{
    return {selectionStart_, selectionEnd_};
}

std::size_t EditorEngine::cursor() const
{
    return cursor_;
}

void EditorEngine::cut()
{
    if (!hasSelection()) {
        return;
    }

    pushUndo();
    copy();
    const std::size_t channels = buffer_.channels();
    std::vector<float> remaining(buffer_.samples());
    remaining.erase(remaining.begin() + static_cast<std::ptrdiff_t>(selectionStart_ * channels),
                    remaining.begin() + static_cast<std::ptrdiff_t>(selectionEnd_ * channels));
    buffer_ = AudioBuffer(buffer_.sampleRate(), channels, std::move(remaining));
    cursor_ = selectionStart_;
    clearSelection();
}

void EditorEngine::copy()
{
    if (!hasSelection()) {
        return;
    }
    const std::size_t channels = buffer_.channels();
    const auto begin = buffer_.samples().begin() + static_cast<std::ptrdiff_t>(selectionStart_ * channels);
    const auto end = buffer_.samples().begin() + static_cast<std::ptrdiff_t>(selectionEnd_ * channels);
    clipboard_ = AudioBuffer(buffer_.sampleRate(), channels, std::vector<float>(begin, end));
}

void EditorEngine::paste()
{
    if (!hasBuffer() || !hasClipboard() || clipboard_.channels() != buffer_.channels()) {
        return;
    }

    pushUndo();
    const std::size_t channels = buffer_.channels();
    const std::size_t insertFrame = hasSelection() ? selectionStart_ : cursor_;
    const std::size_t removeEnd = hasSelection() ? selectionEnd_ : cursor_;
    std::vector<float> samples(buffer_.samples());
    samples.erase(samples.begin() + static_cast<std::ptrdiff_t>(insertFrame * channels),
                  samples.begin() + static_cast<std::ptrdiff_t>(removeEnd * channels));
    const auto& clipboardSamples = clipboard_.samples();
    samples.insert(samples.begin() + static_cast<std::ptrdiff_t>(insertFrame * channels),
                   clipboardSamples.begin(),
                   clipboardSamples.end());
    cursor_ = insertFrame + clipboard_.frameCount();
    buffer_ = AudioBuffer(buffer_.sampleRate(), channels, std::move(samples));
    clearSelection();
}

void EditorEngine::undo()
{
    if (undoStack_.empty()) {
        return;
    }
    Snapshot current = snapshot();
    Snapshot previous = undoStack_.back();
    undoStack_.pop_back();
    redoStack_.push_back(std::move(current));
    restore(previous);
}

void EditorEngine::redo()
{
    if (redoStack_.empty()) {
        return;
    }
    Snapshot current = snapshot();
    Snapshot next = redoStack_.back();
    redoStack_.pop_back();
    undoStack_.push_back(std::move(current));
    restore(next);
}

bool EditorEngine::canUndo() const
{
    return !undoStack_.empty();
}

bool EditorEngine::canRedo() const
{
    return !redoStack_.empty();
}

void EditorEngine::fadeIn()
{
    applyFade(true);
}

void EditorEngine::fadeOut()
{
    applyFade(false);
}

void EditorEngine::normalize(float targetDb)
{
    if (!hasBuffer() || buffer_.isEmpty() || !std::isfinite(targetDb)) {
        return;
    }
    targetDb = std::clamp(targetDb, -60.0F, 0.0F);

    const std::size_t start = hasSelection() ? selectionStart_ : 0;
    const std::size_t end = hasSelection() ? selectionEnd_ : buffer_.frameCount();
    float peak = 0.0F;
    for (std::size_t frame = start; frame < end; ++frame) {
        for (std::uint16_t channel = 0; channel < buffer_.channels(); ++channel) {
            peak = std::max(peak, std::abs(buffer_.sample(frame, channel)));
        }
    }
    if (peak == 0.0F) {
        return;
    }

    pushUndo();
    const float targetPeak = std::pow(10.0F, targetDb / 20.0F);
    const float gain = targetPeak / peak;
    for (std::size_t frame = start; frame < end; ++frame) {
        for (std::uint16_t channel = 0; channel < buffer_.channels(); ++channel) {
            buffer_.setSample(frame, channel, buffer_.sample(frame, channel) * gain);
        }
    }
}

EditorEngine::Snapshot EditorEngine::snapshot() const
{
    return {buffer_, selectionStart_, selectionEnd_, cursor_};
}

void EditorEngine::pushUndo()
{
    if (!hasBuffer()) {
        return;
    }
    undoStack_.push_back(snapshot());
    redoStack_.clear();
}

void EditorEngine::restore(const Snapshot& snapshot)
{
    buffer_ = snapshot.buffer;
    selectionStart_ = snapshot.selectionStart;
    selectionEnd_ = snapshot.selectionEnd;
    cursor_ = snapshot.cursor;
}

void EditorEngine::applyFade(bool fadeIn)
{
    if (!hasBuffer() || buffer_.isEmpty()) {
        return;
    }

    const std::size_t start = hasSelection() ? selectionStart_ : 0;
    const std::size_t end = hasSelection() ? selectionEnd_ : buffer_.frameCount();
    const std::size_t length = end - start;
    if (length == 0) {
        return;
    }

    pushUndo();
    for (std::size_t index = 0; index < length; ++index) {
        const float position = length == 1
            ? 1.0F
            : static_cast<float>(index) / static_cast<float>(length - 1);
        const float gain = length == 1 ? 1.0F : (fadeIn ? position : 1.0F - position);
        const std::size_t frame = start + index;
        for (std::uint16_t channel = 0; channel < buffer_.channels(); ++channel) {
            buffer_.setSample(frame, channel, buffer_.sample(frame, channel) * gain);
        }
    }
}

}
