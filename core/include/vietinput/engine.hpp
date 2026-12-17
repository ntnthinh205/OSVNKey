#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "vietinput/config.hpp"
#include "vietinput/history.hpp"
#include "vietinput/processor.hpp"

namespace vietinput {

struct EditAction {
    std::size_t deleteBack = 0;
    std::u32string insertText;
    bool passthrough = false;

    bool isNoop() const {
        return deleteBack == 0 && insertText.empty() && !passthrough;
    }
};

// Compute minimal common-prefix diff to transform `previous` into `next`.
EditAction computeDiff(std::u32string_view previous, std::u32string_view next);

struct EngineUpdate {
    std::u32string preedit;
    std::optional<std::u32string> committed;
    EditAction action;
    bool restoredFromHistory = false;
};

class Engine {
public:
    explicit Engine(EngineConfig config = {});

    const EngineConfig& config() const;
    void setConfig(const EngineConfig& config);

    EngineUpdate insert(char32_t ch);
    EngineUpdate backspace();
    EngineUpdate commit();
    EngineUpdate reset();

    void invalidateHistory();
    void clearActiveTone();
    bool restoreFromSurroundingText(std::u32string_view word);
    std::size_t historySize() const;

    const std::u32string& preedit() const;
    bool hasComposition() const;

private:
    EngineConfig config_;
    WordState active_;
    std::u32string preedit_;
    HistoryStack history_;

    static bool isTrackableDelimiter(char32_t ch);
};

} // namespace vietinput
