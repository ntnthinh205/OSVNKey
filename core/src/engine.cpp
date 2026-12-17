#include "vietinput/engine.hpp"

#include <algorithm>
#include <utility>

namespace vietinput {

EditAction computeDiff(std::u32string_view previous, std::u32string_view next) {
    const std::size_t minLen = std::min(previous.size(), next.size());
    std::size_t prefixLen = 0;
    while (prefixLen < minLen && previous[prefixLen] == next[prefixLen]) {
        ++prefixLen;
    }

    return EditAction{
        .deleteBack = previous.size() - prefixLen,
        .insertText = std::u32string(next.substr(prefixLen)),
        .passthrough = false,
    };
}

bool Engine::isTrackableDelimiter(char32_t ch) {
    switch (ch) {
        case U' ':
        case U'.':
        case U',':
        case U';':
        case U':':
        case U'!':
        case U'?':
        case U')':
        case U']':
        case U'}':
        case U'"':
        case U'\'':
            return true;
        default:
            return false;
    }
}

Engine::Engine(EngineConfig config) : config_(config) {}

const EngineConfig& Engine::config() const {
    return config_;
}

void Engine::setConfig(const EngineConfig& config) {
    config_ = config;
    if (!active_.empty()) {
        preedit_ = active_.render();
    }
}

EngineUpdate Engine::insert(char32_t ch) {
    if (isWordKey(ch, active_, config_)) {
        const std::u32string previous = preedit_;
        applyKey(active_, ch, config_);
        preedit_ = active_.render();

        return EngineUpdate{
            .preedit = preedit_,
            .committed = std::nullopt,
            .action = computeDiff(previous, preedit_),
            .restoredFromHistory = false,
        };
    }

    // Delimiter or non-word character.
    if (!active_.empty()) {
        std::u32string committedWord = preedit_;
        if (config_.enablePostSpaceEdit && isTrackableDelimiter(ch)) {
            history_.push(CommittedToken{
                .word = std::move(active_),
                .rendered = committedWord,
                .delimiters = std::u32string(1, ch),
            });
        } else {
            history_.clear();
        }
        active_.clear();
        preedit_.clear();
        committedWord.push_back(ch);

        return EngineUpdate{
            .preedit = {},
            .committed = std::move(committedWord),
            .action = EditAction{.passthrough = true},
            .restoredFromHistory = false,
        };
    }

    // Active composition is empty.
    if (config_.enablePostSpaceEdit && isTrackableDelimiter(ch) && !history_.empty()) {
        history_.top().delimiters.push_back(ch);
    } else if (!isTrackableDelimiter(ch)) {
        history_.clear();
    }

    return EngineUpdate{
        .preedit = {},
        .committed = std::u32string(1, ch),
        .action = EditAction{.passthrough = true},
        .restoredFromHistory = false,
    };
}

EngineUpdate Engine::backspace() {
    if (!active_.empty()) {
        const std::u32string previous = preedit_;
        active_.backspace();
        preedit_ = active_.render();

        return EngineUpdate{
            .preedit = preedit_,
            .committed = std::nullopt,
            .action = computeDiff(previous, preedit_),
            .restoredFromHistory = false,
        };
    }

    if (config_.enablePostSpaceEdit && !history_.empty()) {
        auto& top = history_.top();
        if (!top.delimiters.empty()) {
            top.delimiters.pop_back();
            if (top.delimiters.empty()) {
                CommittedToken restored = history_.pop();
                active_ = std::move(restored.word);
                preedit_ = active_.render();
                return EngineUpdate{
                    .preedit = preedit_,
                    .committed = std::nullopt,
                    .action = EditAction{.passthrough = true},
                    .restoredFromHistory = true,
                };
            }
            return EngineUpdate{
                .preedit = {},
                .committed = std::nullopt,
                .action = EditAction{.passthrough = true},
                .restoredFromHistory = false,
            };
        }

        // Token was committed with no trailing delimiter (e.g., via explicit commit()):
        // pop it and immediately delete its trailing character.
        CommittedToken restored = history_.pop();
        active_ = std::move(restored.word);
        const std::u32string previous = active_.render();
        active_.backspace();
        preedit_ = active_.render();
        return EngineUpdate{
            .preedit = preedit_,
            .committed = std::nullopt,
            .action = computeDiff(previous, preedit_),
            .restoredFromHistory = true,
        };
    }

    return EngineUpdate{
        .preedit = {},
        .committed = std::nullopt,
        .action = EditAction{.passthrough = true},
        .restoredFromHistory = false,
    };
}

EngineUpdate Engine::commit() {
    EngineUpdate result{
        .preedit = {},
        .committed = std::nullopt,
        .action = {},
        .restoredFromHistory = false,
    };
    if (!preedit_.empty()) {
        result.committed = preedit_;
        if (config_.enablePostSpaceEdit) {
            history_.push(CommittedToken{
                .word = std::move(active_),
                .rendered = preedit_,
                .delimiters = {},
            });
        }
    }
    active_.clear();
    preedit_.clear();

    return result;
}

EngineUpdate Engine::reset() {
    active_.clear();
    preedit_.clear();
    history_.clear();

    return EngineUpdate{
        .preedit = {},
        .committed = std::nullopt,
        .action = {},
        .restoredFromHistory = false,
    };
}

void Engine::invalidateHistory() {
    history_.clear();
}

void Engine::clearActiveTone() {
    if (!active_.empty() && !active_.restoredRaw) {
        active_.syllable.tone = Tone::None;
        preedit_ = active_.render();
    }
}

bool Engine::restoreFromSurroundingText(std::u32string_view word) {
    if (word.empty()) {
        return false;
    }
    active_.clear();
    active_.syllable = Syllable::fromUnicode(word);
    active_.rawKeys = std::u32string(word);
    active_.restoredRaw = false;
    preedit_ = std::u32string(word);
    return true;
}

std::size_t Engine::historySize() const {
    return history_.size();
}

const std::u32string& Engine::preedit() const {
    return preedit_;
}

bool Engine::hasComposition() const {
    return !active_.empty();
}

} // namespace vietinput
