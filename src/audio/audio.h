// Sound: WAV and Vorbis loading, and a positional mixer on its own thread straight to WASAPI.
// The retail engine mixes 50-140 ms ahead through DirectSound; this runs at the device's smallest period.
#pragma once
#include "core/fs.h"
#include <map>

// Every sound belongs to a group with its own volume.
enum SoundGroup { SND_OTHER, SND_WEAPONS, SND_ENEMY_WEAPONS, SND_STEPS, SND_VOICES, SND_ITEMS, SND_AMBIENT,
    SND_FEEDBACK, SND_ANNOUNCER, SND_GROUPS };
struct Pcm {
    int channels = 0, rate = 0;
    bool exact = false;
    std::vector<float> data;
};
bool decodeVorbis(const Bytes& file, Pcm& out);
bool decodeWav(const Bytes& file, Pcm& out);
float vorbisSelfTest();
bool decodeAnyFile(const std::string& path, Pcm& out);   // wav and ogg here, mp3, m4a, flac and wma through Windows
// built-in hit sounds: name, label
bool makeTone(const std::string& name, Pcm& out);
const std::vector<std::pair<const char*, const char*>>& toneNames();

class Audio {
public:
    Audio();
    ~Audio();
    bool init(const Vfs* fs, bool silent = false);
    void shutdown();   // silent: loads sounds but opens no device
    int load(const std::string& name);   // -1 when missing; decoded once, resampled to the device rate
    void preload(const std::vector<std::string>& names);
    void preloadLater(const std::vector<std::string>& names);   // by another thread, for during a match
    void playLater(const std::string& name, float volume, int group);   // at the listener, as soon as it is loaded
    void forgetMissing();   // looks again for what was not there, after new files came in
    void move(int entity, Vec3 pos);   // what an entity is already playing goes with it
    // positional; sounds of one entity overlap
    void play(int sound, Vec3 pos, int entity, int channel, float volume = 1, int group = SND_OTHER);
    int loadExtra(const std::string& key, const Pcm& p);   // a sound that is not part of the game
    // heard at the listener, never attenuated
    void playLocal(int sound, float volume = 1, int group = SND_OTHER, float pitch = 1);
    // One tone that goes on for so many ms from now. Called again before it ends it simply continues, so a missing call is
    // heard as a gap. bright: more overtones
    void hold(float hz, float volume, double ms, bool bright);
    // One sound again and again, `every` ms apart to the sample, for so many ms from now. Starts at once; called again before it
    // ends it goes on in the same beat.
    void beat(int sound, float volume, int group, float pitch, double every, double ms);
    void release();   // ends both now
    // call every frame while it should sound
    void loop(int sound, Vec3 pos, int entity, float volume = 1, int group = SND_OTHER);
    void frame(Vec3 listener, const Axis& axis, int self);   // commits listener and loops
    void stopAll();
    float volume = 0.5f, groups[SND_GROUPS] = {1, 1, 1, 1, 1, 1, 1, 1, 1};
    bool headphones = false;   // place sounds around the head instead of between two speakers
    void startOffline(int rate);   // no device; render() then gives the sound, for tests
    void render(float* stereo, int frames);
    double latencyMs() const, blockMs() const;
    std::string timing() const;
    void trimStart(int sound);   // trimStart: cut silence in front, for sounds that must be heard at once
    int activeVoices() const;
    std::map<int, int>* heard = nullptr;   // tests: how often each sound was started, loops as -1 - sound
    std::string nameOf(int sound) const;
    const std::string& deviceName() const;
private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
enum SoundChannel { CHAN_AUTO, CHAN_LOCAL, CHAN_WEAPON, CHAN_VOICE, CHAN_ITEM, CHAN_BODY, CHAN_ANNOUNCER };
