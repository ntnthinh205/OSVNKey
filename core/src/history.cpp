#include "vietinput/history.hpp"

#include <utility>

namespace vietinput {

HistoryStack::HistoryStack(std::size_t maxEntries) : maxEntries_(maxEntries) {}

void HistoryStack::push(CommittedToken token) {
    if (maxEntries_ == 0) {
        return;
    }
    if (tokens_.size() >= maxEntries_) {
        tokens_.pop_front();
    }
    tokens_.push_back(std::move(token));
}

bool HistoryStack::empty() const {
    return tokens_.empty();
}

std::size_t HistoryStack::size() const {
    return tokens_.size();
}

CommittedToken& HistoryStack::top() {
    return tokens_.back();
}

const CommittedToken& HistoryStack::top() const {
    return tokens_.back();
}

CommittedToken HistoryStack::pop() {
    CommittedToken token = std::move(tokens_.back());
    tokens_.pop_back();
    return token;
}

void HistoryStack::clear() {
    tokens_.clear();
}

} // namespace vietinput
