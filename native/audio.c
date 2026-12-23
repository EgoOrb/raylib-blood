// Expose the fields protected by miniaudio's mixer lock as a single snapshot.
#include "raudio.c"

typedef struct {
    unsigned int sample_rate, channels, format, period, default_size;
} PlaybackDevice;
PlaybackDevice brl_playback_device(void) {
    return (PlaybackDevice){ AUDIO.System.device.sampleRate, AUDIO.System.device.playback.channels,
        AUDIO.System.device.playback.format, AUDIO.System.device.playback.internalPeriodSizeInFrames,
        AUDIO.Buffer.defaultSize };
}

typedef struct {
    unsigned int size, cursor, processed;
    bool first_free, second_free;
} AudioProgress;
AudioProgress brl_audio_progress(rAudioBuffer *b) {
    ma_mutex_lock(&AUDIO.System.lock);
    AudioProgress p = {b->sizeInFrames, b->frameCursorPos, b->framesProcessed,
                       b->isSubBufferProcessed[0], b->isSubBufferProcessed[1]};
    ma_mutex_unlock(&AUDIO.System.lock);
    return p;
}

unsigned char *brl_audio_data(rAudioBuffer *buffer) { return buffer->data; }
void brl_audio_loop(rAudioBuffer *buffer) { buffer->looping = true; }
void brl_audio_attach(rAudioBuffer *buffer, unsigned char *data, unsigned int frames) {
    ma_mutex_lock(&AUDIO.System.lock);
    buffer->sizeInFrames = frames;
    buffer->data = data;
    ma_mutex_unlock(&AUDIO.System.lock);
}

unsigned char *brl_qoa(const unsigned char *data, unsigned int frames, unsigned int channels, unsigned int rate, int *size) {
    qoa_desc desc = { 0 };
    desc.channels = channels;
    desc.samplerate = rate;
    desc.samples = frames;
    return qoa_encode((const short *)data, &desc, size);
}

// raylib's callback ABI passes a frame count without a context pointer. Each
// thunk supplies the source format or the mixer's stereo channel count, so
// the Blood callback receives a bounded slice and never needs a raw address.
typedef void (*Fill)(unsigned char *, size_t);
typedef void (*Process)(float *, size_t);
typedef struct {
    rAudioBuffer *buffer;
    Fill fill;
    Process process;
    size_t stride;
} AudioHook;
#define HOOKS(X) X(0) X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) X(13) X(14) X(15) \
                 X(16) X(17) X(18) X(19) X(20) X(21) X(22) X(23) X(24) X(25) X(26) X(27) X(28) X(29) X(30) X(31)
#define THUNK(i) static void brl_hook_##i(void *data, unsigned int frames) { \
    AudioHook h = hooks[i]; \
    if (h.fill) h.fill(data, frames*h.stride); \
    else if (h.process) h.process(data, (size_t)frames*AUDIO_DEVICE_CHANNELS); \
}
#define REF(i) brl_hook_##i,
static AudioHook hooks[32];
HOOKS(THUNK)
static const AudioCallback thunks[] = { HOOKS(REF) };
#undef REF
#undef THUNK
#undef HOOKS

// Registration and release run on the application thread. The mixer lock in
// Set/Attach/Detach serializes publication and retirement with audio callbacks.
static void remove_hook(size_t i) {
    AudioStream stream = { .buffer = hooks[i].buffer };
    if (hooks[i].fill) SetAudioStreamCallback(stream, NULL);
    else if (stream.buffer) DetachAudioStreamProcessor(stream, thunks[i]);
    else DetachAudioMixedProcessor(thunks[i]);
    hooks[i] = (AudioHook){ 0 };
}

static void remove_hooks(rAudioBuffer *buffer) {
    for (size_t i = 0; i < sizeof hooks/sizeof *hooks; ++i)
        if ((hooks[i].fill || hooks[i].process) && hooks[i].buffer == buffer) remove_hook(i);
}

bool brl_audio_callback(rAudioBuffer *buffer, Fill fill) {
    if (!buffer || !IsAudioDeviceReady()) return false;
    for (size_t i = 0; i < sizeof hooks/sizeof *hooks; ++i)
        if (hooks[i].buffer == buffer && hooks[i].fill) remove_hook(i);
    if (!fill) return true;
    for (size_t i = 0; i < sizeof hooks/sizeof *hooks; ++i) {
        if (hooks[i].fill || hooks[i].process) continue;
        size_t stride = ma_get_bytes_per_frame(buffer->converter.formatIn, buffer->converter.channelsIn);
        hooks[i] = (AudioHook){ .buffer = buffer, .fill = fill, .stride = stride };
        SetAudioStreamCallback((AudioStream){ .buffer = buffer }, thunks[i]);
        return true;
    }
    return false;
}

bool brl_audio_processor(rAudioBuffer *buffer, Process process, bool attach) {
    if (!process || !IsAudioDeviceReady()) return false;
    for (size_t i = 0; i < sizeof hooks/sizeof *hooks; ++i) {
        if (hooks[i].buffer == buffer && hooks[i].process == process) {
            if (!attach) remove_hook(i);
            return true;
        }
    }
    if (!attach) return false;
    for (size_t i = 0; i < sizeof hooks/sizeof *hooks; ++i) {
        if (hooks[i].fill || hooks[i].process) continue;
        hooks[i] = (AudioHook){ .buffer = buffer, .process = process };
        if (buffer) AttachAudioStreamProcessor((AudioStream){ .buffer = buffer }, thunks[i]);
        else AttachAudioMixedProcessor(thunks[i]);
        return true;
    }
    return false;
}

void brl_release_audio(rAudioBuffer *buffer) {
    if (!buffer) return;
    remove_hooks(buffer);
    StopAudioBuffer(buffer);
    // Alias and source share PCM. Only the last buffer may free it.
    ma_mutex_lock(&AUDIO.System.lock);
    for (rAudioBuffer *b = AUDIO.Buffer.first; b; b = b->next) {
        if (b != buffer && b->data == buffer->data) {
            buffer->data = NULL;
            buffer->sizeInFrames = 0;
            break;
        }
    }
    ma_mutex_unlock(&AUDIO.System.lock);
    UnloadAudioBuffer(buffer);
}

void brl_audio_update(rAudioBuffer *buffer, const unsigned char *data, size_t n) {
    if (!buffer || !buffer->data || !data || !n) return;
    unsigned int channels = buffer->converter.channelsIn;
    unsigned int bytes = ma_get_bytes_per_sample(buffer->converter.formatIn);
    size_t stride = bytes*channels;
    if (!stride || n%stride || n/stride > buffer->sizeInFrames/2) return;
    AudioStream stream = { .buffer = buffer, .channels = channels, .sampleSize = 8*bytes };
    UpdateAudioStream(stream, data, (int)(n/stride));
}

void brl_sound_update(rAudioBuffer *buffer, const float *data, size_t n) {
    if (!buffer || !buffer->data || !data || n%2 || n/2 > buffer->sizeInFrames) return;
    // Other aliases may be mixing from this PCM allocation.
    StopAudioBuffer(buffer);
    ma_mutex_lock(&AUDIO.System.lock);
    memcpy(buffer->data, data, n*sizeof(float));
    ma_mutex_unlock(&AUDIO.System.lock);
}

// Codecs can retain their input for the entire life of a stream.
typedef struct { Music value; unsigned char *source; } MusicHandle;
typedef struct { Music value; MusicHandle *handle; } MusicState;
MusicState brl_open_music(const char *name, const unsigned char *bytes, size_t count, bool memory) {
    if (!IsAudioDeviceReady() || (memory && (!bytes || !count || count > INT32_MAX))) return (MusicState){0};
    MusicHandle *h = RL_CALLOC(1, sizeof(*h));
    if (!h) return (MusicState){0};
    if (!memory) h->value = LoadMusicStream(name);
    else {
        h->source = RL_MALLOC(count);
        if (!h->source) { RL_FREE(h); return (MusicState){0}; }
        memcpy(h->source, bytes, count);
        h->value = LoadMusicStreamFromMemory(name, h->source, (int)count);
    }
    return (MusicState){ h->value, h };
}

void brl_music_update(MusicHandle *h, bool loop) {
    h->value.looping = loop;
    UpdateMusicStream(h->value);
}
void brl_music_seek(MusicHandle *h, float seconds) { SeekMusicStream(h->value, seconds); }
void brl_music_stop(MusicHandle *h) { StopMusicStream(h->value); }

void brl_close_music(MusicHandle *h) {
    if (h->value.stream.buffer) remove_hooks(h->value.stream.buffer);
    if (h->value.stream.buffer || h->value.ctxData) UnloadMusicStream(h->value);
    RL_FREE(h->source);
    RL_FREE(h);
}

void brl_close_audio(void) {
    if (!IsAudioDeviceReady()) return;
    if (AUDIO.Buffer.first) {
        TraceLog(LOG_WARNING, "AUDIO: Release sounds, music and streams before closing the device");
        return;
    }
    remove_hooks(NULL);
    CloseAudioDevice();
}
