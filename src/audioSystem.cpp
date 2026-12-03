#include "audioSystem.h"
#include "FMOD/fmod.h"
#include "FMOD/fmod_common.h"
#include "arena.h"
#include "common.h"
#include <cassert>
#include <cstdio>
#include "leveleditor.h"

// global
AudioSystem* g_audioSystem;

static int randomSFX_3 = 0;
static float randomPitch = 0;

static const SoundDataEntry all_sound_data[] = {
  {SFX_ID::FALLBACK, "assets/audio/sfx/fallback.wav"},
  {SFX_ID::FOOTSTEP_1, "assets/audio/sfx/footStepSound_1.wav"},
  {SFX_ID::FOOTSTEP_2, "assets/audio/sfx/footStepSound_2.wav"},
  {SFX_ID::FOOTSTEP_3, "assets/audio/sfx/footStepSound_3.wav"},
  {SFX_ID::FALLING, "assets/audio/sfx/fallingSound.wav"},
  {SFX_ID::MOVING_MUSHROOM, "assets/audio/sfx/fallback.wav"}, // Unused
  {SFX_ID::MUSHROOM_ACID, "assets/audio/sfx/mushroomIntoAcidSound.wav"},
  {SFX_ID::SLIME_CONNECT, "assets/audio/sfx/fallback.wav"}, // Unused
  {SFX_ID::SLIME_DISCONNECT, "assets/audio/sfx/slimeDisconnect.wav"}, // Unused
  {SFX_ID::SLIME_SHUFFLE, "assets/audio/sfx/slimeShuffle.wav"},
  {SFX_ID::GOAL, "assets/audio/sfx/Goal.wav"},
  {SFX_ID::FLOATING_1, "assets/audio/sfx/floating_1.wav"},
  {SFX_ID::FLOATING_2, "assets/audio/sfx/floating_2.wav"},
  {SFX_ID::FLOATING_3, "assets/audio/sfx/floating_3.wav"},

};

void InitializeAudioSystem(AudioSystem* audio, Memory::Arena* arena_main){
  assert(audio->initialized == false);

  size_t memory_size = AUDIO_MEMORY_ALLOWANCE;
  audio->fmod_memory = Memory::CreateSubArena(arena_main, memory_size);
  FMOD_RESULT memory_init_ok = FMOD_Memory_Initialize(audio->fmod_memory, memory_size, nullptr, nullptr, nullptr, FMOD_MEMORY_ALL);
  assert(memory_init_ok == FMOD_OK);

  FMOD_RESULT system_creation_ok = FMOD_System_Create(&audio->sound_system, FMOD_VERSION);
  assert(system_creation_ok == FMOD_OK);

  FMOD_RESULT system_init_ok = FMOD_System_Init(audio->sound_system, AudioSystem::CHANNEL_COUNT, FMOD_INIT_NORMAL, nullptr);
  assert(system_init_ok == FMOD_OK);

  g_audioSystem = audio;

  audio->initialized = true;
}

const int NOT_FOUND = -1;
int GetAvailableChannelIndex(AudioSystem* audio){
  for (int i = 0; i < AudioSystem::CHANNEL_COUNT; i++) {
    FMOD_CHANNEL* channel = audio->channels[i];
    if(channel == nullptr){ // never used before
      return i;
    }
    FMOD_BOOL is_playing = false;
    FMOD_Channel_IsPlaying(channel, &is_playing);
    if(is_playing == false){
      return i;
    }
  }

  return NOT_FOUND;
}

void PlaySFX(SFX_ID id, float volume, float pitch){
  assert(id != SFX_ID::COUNT);
  FMOD_SOUND* sfx = g_audioSystem->soundEffects[(int)id];
  if(sfx == nullptr){
    assert(id != SFX_ID::FALLBACK);
    PlaySFX(SFX_ID::FALLBACK);
  }
  int channel_index = GetAvailableChannelIndex(g_audioSystem);
  if(channel_index == NOT_FOUND){
    return;
  }
  FMOD_CHANNEL** channel_slot = &g_audioSystem->channels[channel_index];

  FMOD_System_PlaySound(g_audioSystem->sound_system, sfx, nullptr, false, channel_slot);
  FMOD_Channel_SetVolume(*channel_slot, volume);
  FMOD_Channel_SetPitch(*channel_slot, pitch);
  printf("Pitch: %.2f\n", pitch);
}

void PlaySong(SONG_ID id){
  g_audioSystem->song_id = id;
  if(g_audioSystem->song != nullptr){
    FMOD_Channel_Stop(g_audioSystem->song_channel);
    FMOD_Sound_Release(g_audioSystem->song);
  }
  FMOD_SYSTEM* system = g_audioSystem->sound_system;
  const char* song_name;
  switch (id) {
  case SONG_ID::THEME:
    song_name = "assets/audio/music/homm2Song.ogg";
    break;
  case SONG_ID::NONE:
    break;
  }



  FMOD_System_CreateStream(system, song_name, FMOD_LOOP_NORMAL, nullptr, &g_audioSystem->song);
  int INFINITE = -1;
  FMOD_Sound_SetLoopCount(g_audioSystem->song, INFINITE);
  FMOD_System_PlaySound(system, g_audioSystem->song, nullptr, false, &g_audioSystem->song_channel);
}

void UpdateAudio(AudioSystem* audio){
  if(g_audioSystem == nullptr || g_audioSystem != audio){
    g_audioSystem = audio;
  }
  assert(audio->initialized);
  FMOD_System_Update(audio->sound_system);
}

void PlayFootStepSFX(AudioSystem* audio, float Volume) {

  int randomStepSFX = rand() % 3;

  while (randomStepSFX == randomSFX_3) {
    randomStepSFX = rand() % 3;
  }
  // TODO: Need better soundeffects for footsteps.
  switch (randomStepSFX) {
    case 0:
      PlaySFX(SFX_ID::FOOTSTEP_1, Volume);
      break;
    case 1:
      PlaySFX(SFX_ID::FOOTSTEP_2, Volume);
      break;
    case 2:
      PlaySFX(SFX_ID::FOOTSTEP_3, Volume);
      break;
  }
  randomSFX_3 = randomStepSFX;
}

void PlayFloatingSFX(AudioSystem* audio, float Volume) {

  // int randomFloatingSFX = rand() % 3;

  float pitch = 0.90f + (rand() % 21) * 0.01f;
  while (randomPitch == pitch) {
    pitch = 0.90f + (rand() % 21) * 0.01f;
  }
  PlaySFX(SFX_ID::FLOATING_1, Volume, pitch);
  randomPitch = pitch;

  // while (randomFloatingSFX == randomSFX_3) {
  //   randomFloatingSFX = rand() % 3;
  // }
  // // TODO: Also need better soundeffects for all of them.
  // switch (randomFloatingSFX) {
  //   case 0:
  //     PlaySFX(SFX_ID::FLOATING_1, Volume, pitch);
  //     break;
  //   case 1:
  //     PlaySFX(SFX_ID::FLOATING_1, Volume, pitch);
  //     break;
  //   case 2:
  //     PlaySFX(SFX_ID::FLOATING_1, Volume, pitch);
  //     break;
  // }
  // randomSFX_3 = randomFloatingSFX;
}


namespace AssetManagement{
  void LoadAllSFX(AudioSystem* audioSystem){
    for (const SoundDataEntry& sound_data : all_sound_data) {
      FMOD_RESULT sound_created_ok = FMOD_System_CreateSound(audioSystem->sound_system, sound_data.path, FMOD_DEFAULT, nullptr, &audioSystem->soundEffects[(int)sound_data.id]);
      if (sound_created_ok != FMOD_OK) {
        // Prints out the song that failed to load.
        printf("Failed loading: %s | error=%d\n", sound_data.path,sound_created_ok);
      }
      assert(sound_created_ok == FMOD_OK);
    }
  }
}
