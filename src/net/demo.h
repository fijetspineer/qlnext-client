// Demo playback with instant seeking. Decoding is fast enough (about 1.5 us per message) that
// rewinding simply replays the stream from the start.
#pragma once
#include "net/protocol.h"
#include <fstream>

class DemoReader {
public:
    bool open(const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        if (!f) return false;
        data_.assign(std::istreambuf_iterator<char>(f), {});
        size_ = data_.size();
        data_.resize(size_ + 8);
        rewind();
        struct Scan : MessageSink {
            DemoReader* d;
            int first = 0, last = 0;

            void onGamestate() override {
                if (!d->map.empty()) return;
                d->map = lower(infoValue(d->parser.gs.cs[0], "mapname"));
                d->items = d->parser.gs.cs[715];
            }

            void onSnapshot(const Snapshot& s) override {
                if (!first) first = s.serverTime;
                last = s.serverTime;
            }
        } sc;
        sc.d = this;
        map.clear();
        items.clear();
        while (next(sc)) {}
        first = sc.first;
        last = sc.last;
        rewind();
        return last > first;
    }

    void rewind() {
        pos_ = 0;
        parser.reset();
        ended = false;
    }

    bool next(MessageSink& s) {
        if (pos_ + 8 > size_) { ended = true; return false; }
        i32 seq, len;
        memcpy(&seq, &data_[pos_], 4);
        memcpy(&len, &data_[pos_ + 4], 4);
        if (len < 0 || pos_ + 8 + size_t(len) > size_) { ended = true; return false; }
        Msg m;
        m.beginRead(&data_[pos_ + 8], len);
        pos_ += 8 + size_t(len);
        if (!parser.parse(m, seq, s)) {
            logf("demo stopped: %s", parser.error.c_str());
            ended = true;
            return false;
        }
        return true;
    }

    ServerMessageParser parser;
    std::string map, items;   // items: what the server used from the Workshop
    int first = 0, last = 0;
    bool ended = false;
private:
    std::vector<u8> data_;
    size_t size_ = 0, pos_ = 0;
};
