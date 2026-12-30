#pragma once

/// Sounds an extension plays on its own, next to CipSoft's sound system. They play at the volume
/// given (0..1), whatever the player's sound options say, and leave CipSoft's channels alone.
/// GUI thread only. A handle is a number above 0 that is never used twice; unknown handles are
/// ignored. A sound that ended gives its handle back by itself.

#include "qtclient/abi/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** A sound effect CipSoft's ambience stream plays now and then over its loop. */
typedef struct QtClientAmbienceEffect {
    uint16_t sound_effect_id;
    /** The mean time between two plays; CipSoft draws each delay within half of it. */
    int64_t delay_ms;
} QtClientAmbienceEffect;

typedef struct QtClientSoundApiV1 {
    /** Plays a sound file (virtual path), again and again when `loop`. 0 when it cannot. */
    uint32_t (*play_file)(const char* virtual_path_utf8, int loop, float volume);
    /** Plays one of CipSoft's numeric sound effects once. 0 when it cannot. */
    uint32_t (*play_effect)(uint16_t sound_effect_id, float volume);
    /** Loops the sound of one of CipSoft's ambience streams. 0 when it cannot. */
    uint32_t (*play_ambience_loop)(uint16_t ambience_stream_id, float volume);
    /** The effects of an ambience stream; caller buffer (types.h). */
    size_t (*ambience_stream_effects)(uint16_t ambience_stream_id, QtClientAmbienceEffect* out, size_t cap);
    void (*set_volume)(uint32_t sound, float volume);
    void (*stop)(uint32_t sound);
} QtClientSoundApiV1;

#ifdef __cplusplus
}
#endif
