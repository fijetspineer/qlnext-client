// Every key arrives twice: as raw input, which opens the chat, and as a letter from Windows. Either can be first. This keeps
// the letter of the key that opened the chat out of it, and loses none that was meant for it.
#pragma once
#include <string>
#include <vector>
#include "core/base.h"

class Typing {
public:
    static constexpr i64 kNear = 300000000;   // both halves of one press are never further apart
    void keyDown(int vk, bool repeat) { vk_ = vk; repeat_ = repeat; }   // from Windows, always right before its letter

    // A letter, 0 for an accent that waits for one. True when it is meant for the field that is open.
    bool letter(wchar_t ch, bool open, i64 now) {
        if (opener_ && vk_ != opener_) opener_ = 0;   // another key: whatever the first one had to say is over
        if (opener_ && (repeat_ || !eaten_)) { eaten_ = true; return false; }
        opener_ = 0;
        if (open) return true;
        if (!repeat_) {
            early_.push_back({vk_, ch, now});
            if (early_.size() > 16) early_.erase(early_.begin());
        }
        return false;
    }

    // This key opened a field. Returns the letters that were typed after it and came too early.
    std::wstring opened(int vk, i64 now) {
        opener_ = vk;
        eaten_ = false;
        std::wstring s;
        for (size_t i = early_.size(); i-- > 0;)
            if (early_[i].vk == vk && now - early_[i].at < kNear) {
                eaten_ = true;
                for (size_t k = i + 1; k < early_.size(); k++) if (early_[k].ch >= 32) s += early_[k].ch;
                if (i + 1 < early_.size()) opener_ = 0;
                break;
            }
        early_.clear();
        return s;
    }

    // Enter sends the message and closes the chat. The raw half of the same press must not open it again.
    void rawEnter(i64 now) { raw_ = now; }
    void sent(i64 now) { sent_ = now - raw_ < kNear ? 0 : now; raw_ = -kNear; }
    bool alreadySent(i64 now) { const i64 at = sent_; sent_ = 0; return at && now - at < kNear; }
private:
    struct Early { int vk; wchar_t ch; i64 at; };
    std::vector<Early> early_;
    int vk_ = 0, opener_ = 0;
    bool repeat_ = false, eaten_ = false;
    i64 raw_ = -kNear, sent_ = 0;
};
