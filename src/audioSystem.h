#pragma once
#include "FMOD/fmod_common.h"

namespace Memory{
  struct Arena;
}

enum class SFX_ID{
  FALLBACK,
  FALLING,
  MUSHROOM_SPLASH,
  SLIME_CONNECT,
  SLIME_DISCONNECT,
  SLIME_SHUFFLE,
  GOAL,
  SLIME_WALK,
  SIZZLE_SLIME_MELTING,
  PUSH,
  HALF_PUSH,
  UI_BUTTON_SELECT,
  UI_BUTTON_PRESSED,
  SOLID_BLOCK,
  ALIEN_AAH,
  LAVA_CREATURE_IN_LAVA,
  WOBBLE,
  ICE_SLIDE,
  ICE_SLIDE_OFF,
  FIRST_TIME_START,
  
  COUNT
};

enum class SONG_ID{
  NONE,
  THEME,
  BACKGROUND_1,
  BACKGROUND_2,
  BACKGROUND_3,
};

struct SoundDataEntry{
  SFX_ID id;
  const char* path;
};

struct AudioSystem{
  bool initialized;
  void* fmod_memory;

  unsigned long long fadeLength;
  float musicDefaultVolume;
  FMOD_CHANNEL* musicChannel_1;
  FMOD_CHANNEL* musicChannel_2;
  FMOD_CHANNEL* currentChannel;
  FMOD_SOUND* songSound_1;
  FMOD_SOUND* songSound_2;
  bool nextChannel;
  bool isMuted;

  FMOD_SYSTEM* sound_system;
  static const int CHANNEL_COUNT = 32;
  FMOD_CHANNEL* channels[CHANNEL_COUNT];
  FMOD_SOUND* soundEffects[(int)SFX_ID::COUNT];
  SONG_ID song_id;
  FMOD_SOUND* song;
  FMOD_CHANNEL* song_channel;

  bool enableSoundEffects;

};

// global promise
extern AudioSystem* g_audioSystem;


void InitializeAudioSystem(AudioSystem* audio, Memory::Arena* arena_main);
void PlaySFX(SFX_ID id, float volume = 1,float pitch = 1);
void PlaySFXContinous(SFX_ID, float volume = 1, float pitch = 1);
void StopSFX(SFX_ID id);
void PauseSFX(SFX_ID id);
void ResumeSFX(SFX_ID id);
void PlaySong(SONG_ID id);
void PlaySlimeWalkSFX(AudioSystem* audio, float volume);
void playBackgroundSong();
float randomPitch();
float randomFloatingPitch();
float randomLowPitch();
void muffleSong(bool paused);
bool muteSong(bool muted);
void IsMutedCheckBeforePlaying ();
float getDefaultMusicVolume(SONG_ID song);
void setDefaultMusicVolume(FMOD_CHANNEL* channel);
void enableAllSoundEffects();
void stopCurrentSong();
void CheckMemoryLeakAudio();
void ReleaseMusic(FMOD_CHANNEL*& channel, FMOD_SOUND*& sound);
void UpdateAudio(AudioSystem* audio);

// Unused/old functions
// void PlayFootStepSFX(AudioSystem* audio, float volume);
// void PlayLavaCreatureIntoLavaSFX(AudioSystem* audio);

namespace AssetManagement{
  void LoadAllSFX(AudioSystem* audioSystem);
}
