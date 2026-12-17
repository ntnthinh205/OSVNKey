#pragma once

#include <cstddef>
#include <deque>
#include <string>

#include "vietinput/processor.hpp"

namespace vietinput {

struct CommittedToken {
    WordState word;
    std::u32string rendered;
    std::u32string delimiters;
};

class HistoryStack {
public:
    explicit HistoryStack(std::size_t maxEntries = 16);

    void push(CommittedToken token);
    bool empty() const;
    std::size_t size() const;
    CommittedToken& top();
    const CommittedToken& top() const;
    CommittedToken pop();
    void clear();

private:
    std::size_t maxEntries_;
    std::deque<CommittedToken> tokens_;
};

} // namespace vietinput
