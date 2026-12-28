#include "audioSystem.h"
#include "FMOD/fmod.h"
#include "FMOD/fmod_common.h"
#include <FMOD/fmod_errors.h>
#include "arena.h"
#include "common.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <random>
// TODO: Put in a wobble sound whenever the slime shakes, but only when the "animation" starts.
// Will fix this late. Have to do it a few frames in the animation so the wobble sound effect doesn't
// get spammed

// TODO: Add a "sliding on ice" sound effect that last the entire duration of the slide
// TODO: Also have to implement it so that it stops when reaching the destination

// TODO: Merge this branch into Main

// TODO: Change volume levels so the music & the SFX fit each other perfectly // Almost perfect

// TODO: Find out if there is a need for a slime disconnect/connect sound effect

// TODO: Add better SFX when pressing menu buttons (OnHold)

// TODO: Add Better SFX when pause/unpause (OnHold)

/* TODO: Check if there is a need for a fade point whenever the Theme song -
*      - SlideShow song is switched out from/to the background track
*/

// global
AudioSystem* g_audioSystem;

// Better random generator according to CLion
static std::random_device rd;
static std::mt19937 rng(rd());
std::uniform_int_distribution<int> randomZeroToTwo(0, 2);

static int randomSFX_3 = 0;
static int previousSong = randomZeroToTwo(rng);
static FMOD_BOOL isPlaying = false;
// Don't actually need this here and can just use g_audioSystem->IsMuted, but it still works for now
static bool IsMuted = false;

static const SoundDataEntry all_sound_data[] = {
  {SFX_ID::FALLBACK,              "assets/audio/sfx/fallback.wav"},
  {SFX_ID::FALLING,               "assets/audio/sfx/Falling.wav"},              // TODO: Maybe Need better sound effect
  {SFX_ID::MUSHROOM_SPLASH,       "assets/audio/sfx/SplashSound.wav"},          // Unused
  {SFX_ID::SLIME_CONNECT,         "assets/audio/sfx/slimeConnect.wav"},         // Unused
  {SFX_ID::SLIME_DISCONNECT,      "assets/audio/sfx/slimeDisconnect_3_2.wav"},  // Unused
  {SFX_ID::SLIME_SHUFFLE,         "assets/audio/sfx/shuffle_mix_2.wav"},
  {SFX_ID::GOAL,                  "assets/audio/sfx/Goal.wav"},
  {SFX_ID::SLIME_WALK,            "assets/audio/sfx/floating.wav"},
  {SFX_ID::SIZZLE_SLIME_MELTING,  "assets/audio/sfx/SlimeMelting_2.wav"},
  {SFX_ID::PUSH,                  "assets/audio/sfx/push.wav"},
  {SFX_ID::HALF_PUSH,             "assets/audio/sfx/halfPush.wav"},
  {SFX_ID::UI_BUTTON_SELECT,      "assets/audio/sfx/UIButtonSwitch.wav"},       // TODO: Need better sound effect
  {SFX_ID::UI_BUTTON_PRESSED,     "assets/audio/sfx/UI_Button_Click_5.wav"},
  {SFX_ID::SOLID_BLOCK,           "assets/audio/sfx/solidBlock.wav"},
  {SFX_ID::ALIEN_AAH,             "assets/audio/sfx/alien_ah.wav"},
  {SFX_ID::LAVA_CREATURE_IN_LAVA, "assets/audio/sfx/LavaCreatureInLava_1.wav"},
  {SFX_ID::WOBBLE,                "assets/audio/sfx/Wobble_1.wav"},
  {SFX_ID::ICE_SLIDE,             "assets/audio/sfx/Ice_Slides.wav"},           // Unused
  {SFX_ID::ICE_SLIDE_OFF,         "assets/audio/sfx/Ice_Slides_Off.wav"},       // Unused
  {SFX_ID::FIRST_TIME_START,      "assets/audio/sfx/First_Time_Start.wav"},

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

  // DEFAULT VOLUME FOR MUSIC HERE!!!
  // g_audioSystem->musicDefaultVolume = 0.4f; (Unused)

  // How long the fade length is (48000 * amount of seconds)
  // VERY IMPORTANT TO USE/DECIDE LATER HOW LONG THE FADE SHOULD BE
  g_audioSystem->fadeLength = 48000 * 4;

  g_audioSystem->enableSoundEffects = true;

  g_audioSystem->songSound_1 = nullptr;
  g_audioSystem->songSound_2 = nullptr;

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

  if (g_audioSystem->enableSoundEffects == false) {
    return;
  }

  assert(id != SFX_ID::COUNT);
  FMOD_SOUND* sfx = g_audioSystem->soundEffects[(int)id];
  if(sfx == nullptr){
    assert(id != SFX_ID::FALLBACK);
    PlaySFX(SFX_ID::FALLBACK, 0.5f);
    printf("No sound found! Missing SFX ID = %d\n", (int)id);
  }
  int channel_index = GetAvailableChannelIndex(g_audioSystem);
  if(channel_index == NOT_FOUND){
    return;
  }
  FMOD_CHANNEL** channel_slot = &g_audioSystem->channels[channel_index];

  FMOD_System_PlaySound(g_audioSystem->sound_system, sfx, nullptr, false, channel_slot);
  FMOD_Channel_SetVolume(*channel_slot, volume);
  FMOD_Channel_SetPitch(*channel_slot, pitch);
}

FMOD_CHANNEL* GetChannelPlayingSound(FMOD_SOUND* sound){
  assert(sound);
  
  for (int i = 0; i < g_audioSystem->CHANNEL_COUNT; ++i) {
    FMOD_CHANNEL* candidate = g_audioSystem->channels[i];
    if (!candidate) continue;

    FMOD_BOOL isPlaying = 0;
    if (FMOD_Channel_IsPlaying(candidate, &isPlaying) != FMOD_OK || !isPlaying)
        continue;

    FMOD_SOUND* channelSfx = nullptr;
    if (FMOD_Channel_GetCurrentSound(candidate, &channelSfx) != FMOD_OK)
        continue;

    if (channelSfx == sound) {
      return candidate;
    }
  }

  return nullptr;
}

void PlaySFXContinous(SFX_ID id, float volume, float pitch){
  FMOD_SOUND* sfx = g_audioSystem->soundEffects[(int)id];
  FMOD_CHANNEL* channel = GetChannelPlayingSound(sfx);

  if (!channel) {
      PlaySFX(id, volume, pitch);
  }
  else{
    FMOD_Channel_SetPaused(channel, false);
  }
}

void StopSFX(SFX_ID id){
  FMOD_SOUND* sfx = g_audioSystem->soundEffects[(int)id];
  FMOD_CHANNEL* channel = GetChannelPlayingSound(sfx);

  if (channel) {
    FMOD_Channel_Stop(channel);
  }
}

void PauseSFX(SFX_ID id){
  FMOD_SOUND* sfx = g_audioSystem->soundEffects[(int)id];
  FMOD_CHANNEL* channel = GetChannelPlayingSound(sfx);

  if (channel){
    FMOD_Channel_SetPaused(channel, true);
  }
}

void ResumeSFX(SFX_ID id){
  FMOD_SOUND* sfx = g_audioSystem->soundEffects[(int)id];
  FMOD_CHANNEL* channel = GetChannelPlayingSound(sfx);

  if (channel){
    FMOD_Channel_SetPaused(channel, false);
  }
}

void PlaySong(SONG_ID id){

  // Before playing song
  printf("Current Song Memory check\n");
  CheckMemoryLeakAudio();

  g_audioSystem->song_id = id;

  printf("\n=== PlaySong(%d) ===\n", (int)id);

  printf("song: %p\n",
      (void*)g_audioSystem->song);

  printf("song_channel: %p\n",
      (void*)g_audioSystem->song_channel);

  printf("musicChannel_1: %p\n",
      (void*)g_audioSystem->musicChannel_1);

  printf("musicChannel_2: %p\n",
      (void*)g_audioSystem->musicChannel_2);

  printf("currentChannel: %p\n",
      (void*)g_audioSystem->currentChannel);

  if (id == SONG_ID::NONE) {
    printf("id = None \n");
    stopCurrentSong();
    g_audioSystem->song_id = SONG_ID::NONE;
    return;
  }

  printf("PlaySong(%d)\n", (int)id);

  if(g_audioSystem->song != nullptr){

    if (g_audioSystem->song_channel != nullptr) {
      FMOD_Channel_Stop(g_audioSystem->song_channel);
      g_audioSystem->song_channel = nullptr;
    }

    FMOD_Sound_Release(g_audioSystem->song);
    g_audioSystem->song = nullptr;

  }

  FMOD_SYSTEM* system = g_audioSystem->sound_system;
  const char* song_name;
  switch (id) {
    case SONG_ID::THEME: {
      song_name = "assets/audio/music/Main_menu.ogg";

      ReleaseMusic(g_audioSystem->musicChannel_1,g_audioSystem->songSound_1);
      ReleaseMusic(g_audioSystem->musicChannel_2,g_audioSystem->songSound_2);
      g_audioSystem->currentChannel = nullptr;
      break;
    }
    case SONG_ID::BACKGROUND_1:
      song_name = "assets/audio/music/background_1.ogg";
      break;
    case SONG_ID::BACKGROUND_2:
      song_name = "assets/audio/music/background_2.ogg";
      break;
    case SONG_ID::BACKGROUND_3:
      song_name = "assets/audio/music/background_3.ogg";
      break;
    default:
      song_name = "assets/audio/music/homm2Song.ogg";
      break;
  }
  if (id == SONG_ID::BACKGROUND_1 || id == SONG_ID::BACKGROUND_2 || id == SONG_ID::BACKGROUND_3) {

    FMOD_CHANNEL* fromMusicChannel =
      g_audioSystem->nextChannel
    ? g_audioSystem->musicChannel_1
    : g_audioSystem->musicChannel_2;

    FMOD_CHANNEL** toMusicChannel =
      g_audioSystem->nextChannel
    ? &g_audioSystem->musicChannel_2
    : &g_audioSystem->musicChannel_1;

    FMOD_SOUND** toSongSound =
      g_audioSystem->nextChannel
    ? &g_audioSystem->songSound_1
    : &g_audioSystem->songSound_2;

    FMOD_RESULT stopResult = FMOD_Channel_Stop(*toMusicChannel);
    FMOD_RESULT releaseResult = FMOD_Sound_Release(*toSongSound);

    // Need to put in FMOD_LOOP_OFF so it doesn't loop infinitely
    FMOD_RESULT result = FMOD_System_CreateStream(system,song_name,FMOD_LOOP_OFF, nullptr, toSongSound);
    FMOD_RESULT playResult = FMOD_System_PlaySound(system, *toSongSound, nullptr, false, toMusicChannel);

    g_audioSystem->currentChannel = *toMusicChannel;
    IsMutedCheckBeforePlaying();
    g_audioSystem->nextChannel = !g_audioSystem->nextChannel;

    unsigned long long dspClock;

    // fromMusicChannel will be a nullptr the first time.
    // Then after a background song switches from one to another, then the fromMusicChannel has value.
    if (fromMusicChannel == nullptr) {
      printf("Check Memory of new Song\n");
      CheckMemoryLeakAudio();
      return;
    }

    FMOD_Channel_GetDSPClock(fromMusicChannel,nullptr,&dspClock);

    // Both the fade in and fade out happens at the same time
    FMOD_Channel_AddFadePoint(fromMusicChannel,dspClock,1.0f);
    FMOD_Channel_AddFadePoint(fromMusicChannel,dspClock + g_audioSystem->fadeLength,0.0f);

    FMOD_Channel_AddFadePoint(*toMusicChannel,dspClock,0.0f);
    FMOD_Channel_AddFadePoint(*toMusicChannel,dspClock + g_audioSystem->fadeLength,1.0f);

  } else {
    // This is used for both the Beginning theme song, the slideshow intro and the ending. It cuts of without a fadePoint
    FMOD_System_CreateStream(system, song_name, FMOD_LOOP_NORMAL, nullptr, &g_audioSystem->song);
    int INFINITE = -1;
    FMOD_Sound_SetLoopCount(g_audioSystem->song, INFINITE);
    FMOD_System_PlaySound(system, g_audioSystem->song, nullptr, false, &g_audioSystem->song_channel);
    g_audioSystem->currentChannel = g_audioSystem->song_channel;
    IsMutedCheckBeforePlaying();
  }
  // After playing song
  printf("Check Memory of new Song replace background song\n");
  CheckMemoryLeakAudio();
}



void PlaySlimeWalkSFX(AudioSystem* audio, float Volume) {

  if (Volume > 0.9) {
    PlaySFX(SFX_ID::SLIME_WALK, Volume, randomFloatingPitch());
  } else {
    PlaySFX(SFX_ID::SLIME_WALK, Volume, randomPitch());
  }

}

void playBackgroundSong() {

  printf("playBackgroundSong called\n");

  int randomSong = randomZeroToTwo(rng);

  while (previousSong == randomSong) {
    randomSong = randomZeroToTwo(rng);
  }

  previousSong = randomSong;
  assert(randomSong > -1 && randomSong < 3 && "randomSong is out of range");
  switch (randomSong) {
    case 0:
      PlaySong(SONG_ID::BACKGROUND_1);
      break;
    case 1:
      PlaySong(SONG_ID::BACKGROUND_2);
      break;
    case 2:
      PlaySong(SONG_ID::BACKGROUND_3);
      break;
    default:
      break;
  }

}

float randomPitch() {
  // Change pitch somewhere between 0.90 - 1.10
  return 0.90f + (rand() % 21) * 0.01f;
}

float randomFloatingPitch() {
  // Change pitch somewhere between 0.80 - 1.00
  return 0.80f + (rand() % 21) * 0.01f;
}

float randomLowPitch() {
  // Change pitch somewhere between 0.70 - 0.90
  return 0.70f + (rand() % 21) * 0.01f;
}


void muffleSong(bool paused) {
  if (paused && !IsMuted) {
    FMOD_Channel_SetVolume(g_audioSystem->currentChannel, getDefaultMusicVolume(g_audioSystem->song_id) / 4);
  } else if (!paused && !IsMuted) {
    setDefaultMusicVolume(g_audioSystem->currentChannel);
  }
}

bool muteSong(bool muted) {
  // Checks if the song is currently muted or not.
  if (muted) {
    setDefaultMusicVolume(g_audioSystem->currentChannel);
    IsMuted = false;
    return false;
  } else if (!muted) {
    FMOD_Channel_SetVolume(g_audioSystem->currentChannel, 0.0f);
    IsMuted = true;
    return true;
  }
  return false;
}

void IsMutedCheckBeforePlaying() {
  if(IsMuted) {
    FMOD_Channel_SetVolume(g_audioSystem->currentChannel,0.0f);
  } else {
    setDefaultMusicVolume(g_audioSystem->currentChannel);
  }
}

// Some music tracks was too loud, So I use these 2 functions to lower the volume of some tracks by default.
float getDefaultMusicVolume(SONG_ID song) {
  switch (song) {
    case SONG_ID::THEME: {
      return 1.0f;
    }
    case SONG_ID::BACKGROUND_1: {
      return 1.0f;
    }
    case SONG_ID::BACKGROUND_2: {
      return 0.35;
    }
    case SONG_ID::BACKGROUND_3: {
      return 0.25;
    }
    case SONG_ID::NONE: {
      return 0.0f;
    }
    default:
      break;
  }
  return false;
}

void setDefaultMusicVolume(FMOD_CHANNEL* channel) {

  if (channel == nullptr) {
    return;
  }
  FMOD_Channel_SetVolume(channel, getDefaultMusicVolume(g_audioSystem->song_id));
}

void enableAllSoundEffects() {
  if (g_audioSystem->enableSoundEffects == true) {
    g_audioSystem->enableSoundEffects = false;
  } else {
    g_audioSystem->enableSoundEffects = true;
  }
}

void stopCurrentSong() {
  printf("stopCurrentSong is called \n");
  if (g_audioSystem->song_channel != nullptr) {
    FMOD_Channel_Stop(g_audioSystem->song_channel);
    g_audioSystem->song_channel = nullptr;
  }

  if (g_audioSystem->song != nullptr) {
    FMOD_Sound_Release(g_audioSystem->song);
    g_audioSystem->song = nullptr;
  }
}

void UpdateAudio(AudioSystem* audio){

  if(g_audioSystem == nullptr || g_audioSystem != audio){
    g_audioSystem = audio;
  }
  assert(audio->initialized);

  // Checks if the backgroundSong is playing or not. And if not, then it calls the playBackgroundSong().
  if (g_audioSystem->currentChannel != nullptr) {
    FMOD_Channel_IsPlaying(g_audioSystem->currentChannel, &isPlaying);

    if (!isPlaying) {
      printf("Starting next song\n");
      playBackgroundSong();
    }
  }

  FMOD_System_Update(audio->sound_system);

}

void ReleaseMusic(FMOD_CHANNEL*& channel, FMOD_SOUND*& sound) {
  if (channel != nullptr) {
    FMOD_RESULT result = FMOD_Channel_Stop(channel);
    if (result == FMOD_OK) {
      channel = nullptr;
    } else {
      printf("Failed channel memory get stats: %d\n", result);
    }
  }
  if (sound != nullptr) {
    FMOD_RESULT result = FMOD_Sound_Release(sound);
    if (result == FMOD_OK) {
      sound = nullptr;
    } else {
      printf("Failed song memory get stats: %d\n", result);
    }
  }
}

void CheckMemoryLeakAudio() {
  int current_AudioMemory = 0;
  int max_AudioMemory = 0;

  FMOD_RESULT result = FMOD_Memory_GetStats(&current_AudioMemory, &max_AudioMemory,true);
  if (result != FMOD_OK) {
    printf("Failed memory get stats: %d\n", result);
  }

  printf("Audio Memory: Current = %.2f KB | Max = %.2f KB\n",
    current_AudioMemory/1024.0,
    max_AudioMemory/1024.0);
}

namespace AssetManagement{
  void LoadAllSFX(AudioSystem* audioSystem){
    for (const SoundDataEntry& sound_data : all_sound_data) {
      FMOD_RESULT sound_created_ok = FMOD_System_CreateSound(audioSystem->sound_system, sound_data.path, FMOD_DEFAULT, nullptr, &audioSystem->soundEffects[(int)sound_data.id]);
      if (sound_created_ok != FMOD_OK) {
        // Prints out the song that failed to load.
        printf("Failed loading: %s | error=%d | %s\n",sound_data.path,(int)sound_created_ok,FMOD_ErrorString(sound_created_ok)
        );
      }
      assert(sound_created_ok == FMOD_OK);
    }
  }
}

// {SFX_ID::FOOTSTEP_1,            "assets/audio/sfx/footStepSound_1.wav"},
// {SFX_ID::FOOTSTEP_2,            "assets/audio/sfx/footStepSound_2.wav"},
// {SFX_ID::FOOTSTEP_3,            "assets/audio/sfx/footStepSound_3.wav"},

// void PlayFootStepSFX(AudioSystem* audio, float Volume) {
//
//   PlayFloatingSFX(audio, 1);
//
//   // int randomStepSFX = rand() % 3;
//   //
//   // while (randomStepSFX == randomSFX_3) {
//   //   randomStepSFX = rand() % 3;
//   // }
//   //
//   // switch (randomStepSFX) {
//   //   case 0:
//   //     PlaySFX(SFX_ID::FOOTSTEP_1, Volume);
//   //     break;
//   //   case 1:
//   //     PlaySFX(SFX_ID::FOOTSTEP_2, Volume);
//   //     break;
//   //   case 2:
//   //     PlaySFX(SFX_ID::FOOTSTEP_3, Volume);
//   //     break;
//   // }
//   // PlayFloatingSFX(audio, 0.15);
//   // // PlaySFX(SFX_ID::WOBBLE, 0.5); Bad place to put it. Needs to start when the animation of the wobbles-
//   // // -has gone on for a few frames. So in other words. Standing still for a few frames makes the sound-
//   // // -effect play
//   // randomSFX_3 = randomStepSFX;
// }

// void PlayLavaCreatureIntoLavaSFX(AudioSystem* audio) {
//   PlaySFX(SFX_ID::LAVA_CREATURE_IN_LAVA);
// }
