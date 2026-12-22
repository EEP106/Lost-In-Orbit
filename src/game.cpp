#include "game.h"
#include "SDL3/SDL_blendmode.h"
#include "SDL3/SDL_render.h"
#include "SDL3/SDL_scancode.h"
#include "SDL3_Image/SDL_image.h"
#include "arena.h"
#include "audioSystem.h"
#include "button.h"
#include "common.h"
#include "dev_gui.h"
#include "command.h"
#include "entity.h"
#include "fontLibrary.h"
#include "gameState.h"
#include "game_logic.h"
#include "imgui/imgui.h"
#include "input.h"
#include "leveleditor.h"
#include "levels.h"
#include "mainmenu.h"
#include "rendering.h"
#include "spriteLibrary.h"
#include "levelRenderer.h"
#include "tilesetLibrary.h"
#include "rippleShaders.h"
#include "warpShader.h"
#include "movement.h"
#include "slime.h"
#include "levelSelectMenu.h"
#include "videoPlayer.h"
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <random>

static std::random_device rd;
static std::mt19937 rng(rd());
std::uniform_real_distribution<float> distribution(20.0f, 60.0f);
#include <iostream>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
}


// bool to control whether walkable outlines are shown
static bool show_grid = false;
static bool speed_up = false;
static bool show_controls = true;
static bool g_keep_level = false;
static bool g_intro_ended = false;
static int last_tutorial_level = 9; // 1 less then the level number since elevel 1 is level[0]
static bool Paused = false;
static float randomAlienNoiseTime = distribution(rng);

// Every level needs it's path here
static const LevelInfo LEVELS[] = {
  // Normal
  {"assets/levels/level_01.tmj", "Arrow keys/WASD to move", 3, LevelGroup::Normal},
  {"assets/levels/level_02.tmj", "Press ESC for the full controls", 3, LevelGroup::Normal},
  {"assets/levels/level_03.tmj", "", 3, LevelGroup::Normal},
  {"assets/levels/level_04.tmj", "Z to undo, R to reset. ", 3, LevelGroup::Normal},
  {"assets/levels/level_05.tmj", "", 3, LevelGroup::Normal},
  {"assets/levels/level_06.tmj", "", 3, LevelGroup::Normal},
  {"assets/levels/level_07.tmj", "Use the enviroment to move inside the slime", 3, LevelGroup::Normal},
  {"assets/levels/level_08.tmj", "", 3, LevelGroup::Normal},
  {"assets/levels/level_09.tmj", "", 3, LevelGroup::Normal},
  {"assets/levels/level_10.tmj", "Use the enviroment to shape yourself",3, LevelGroup::Normal},
  {"assets/levels/level_11.tmj", "Press the MAP button in the pause menu to play or replay another level", 3, LevelGroup::Normal},
  {"assets/levels/level_12.tmj", "", 3, LevelGroup::Normal},
  {"assets/levels/level_13.tmj", "", 3, LevelGroup::Normal},
  {"assets/levels/level_14.tmj", "", 3, LevelGroup::Normal},
  {"assets/levels/level_15.tmj", "", 3, LevelGroup::Normal},

  // Lava
  {"assets/levels/Lava_level_01.tmj", "", 3, LevelGroup::Lava},
  {"assets/levels/Lava_level_02.tmj", "", 3, LevelGroup::Lava},
  {"assets/levels/Lava_level_03.tmj", "", 3, LevelGroup::Lava},
  {"assets/levels/Lava_level_04.tmj", "", 3, LevelGroup::Lava},
  {"assets/levels/Lava_level_05.tmj", "", 3, LevelGroup::Lava},
  {"assets/levels/Lava_level_06.tmj", "", 3, LevelGroup::Lava},
  {"assets/levels/Lava_level_07.tmj", "", 3, LevelGroup::Lava},
  {"assets/levels/Lava_level_08.tmj", "", 3, LevelGroup::Lava},

  // Ice
  // {"assets/levels/Ice_level_01.tmj", "", 3, LevelGroup::Ice},

  // Lava + Ice
  // {"assets/levels/LavaIce_level_01.tmj", "", 3, LevelGroup::LavaIce},

  // Hiden
  {"assets/levels/level_end.tmj",  "THANK YOU FOR PLAYING!", 3, LevelGroup::Hidden},
  {"assets/levels/level_Test.tmj", "Test level", 3, LevelGroup::Hidden},
};
static const int LEVEL_COUNT = (int)std::size(LEVELS);

static const char* SAVE_PATH = "savegame.txt";

static void SaveProgress(Gameplay* gameplay){
  std::ofstream out(SAVE_PATH, std::ios::trunc);
  if(!out) return;
  if(seen_intro) out << "#seen_intro\n";
  for(int i = 0; i < LEVEL_COUNT; i++){
    if(gameplay->levelCompleted[i]) out << LEVELS[i].path << '\n';
  }
}

static void LoadProgress(Gameplay* gameplay){
  std::fill(std::begin(gameplay->levelCompleted), std::end(gameplay->levelCompleted), false);
  seen_intro = false;
  std::ifstream in(SAVE_PATH);
  std::string line;
  while(std::getline(in, line)){
    if(line == "#seen_intro") seen_intro = true;
    for(int i = 0; i < LEVEL_COUNT; i++){
      if(line == LEVELS[i].path) gameplay->levelCompleted[i] = true;
    }
  }
  completed_tutorial = gameplay->levelCompleted[last_tutorial_level];
}

void ResetProgress(Gameplay* gameplay){
  std::fill(std::begin(gameplay->levelCompleted), std::end(gameplay->levelCompleted), false);
  completed_tutorial = false;
  seen_intro = false;
  SaveProgress(gameplay);
}

void CompleteAllLevels(Gameplay* gameplay){
  std::fill(std::begin(gameplay->levelCompleted), std::end(gameplay->levelCompleted), false);
  for(int i = 0; i < LEVEL_COUNT; i++){
    gameplay->levelCompleted[i] = true;
  }
  completed_tutorial = true;
  seen_intro = true;
  SaveProgress(gameplay);
}

int GetTutorialStartLevel(const Gameplay* gameplay){
  for(int i = 0; i <= last_tutorial_level; i++){
    if(!gameplay->levelCompleted[i]) return i;
  }
  return last_tutorial_level;
}
extern "C" {
  
  void InitializeGame(Gameplay* gameplay, Arena* arena_levels, Tileset* tilesetBuffer){
    gameplay->pending_level = -1;
    gameplay->paused = false;
    gameplay->pause_index = 0;

    gameplay->loadedLevelCount = 0;
    
  for(const LevelInfo& info : LEVELS){
    const char* path = info.path;
    if(!std::filesystem::exists(path)){
      fprintf(stderr, "CRASH: level file not found: %s\n", path);
      fflush(stderr);
      assert(false && "Level file listed in LEVEL_PATHS does not exist");
      std::abort();
    }
    LevelData* level = &gameplay->levels[gameplay->loadedLevelCount++];
    *level = {};
    CreateLevel(arena_levels, level, &tilesetBuffer[(int)TILESETS::Dungeon], path);
  }
    LoadProgress(gameplay);
    gameplay->initialized = true;
  }
  
  void Initialize(GameData* data, SDL_Window* window, SDL_Renderer* renderer){
  
  SDL_Surface* icon = IMG_Load("assets/sprites/Game_Logo.png");
  if (icon) {
    SDL_SetWindowIcon(window, icon);
    SDL_DestroySurface(icon);
  }
    data->editor_data.editor.object_to_place_id = ENTITY_ID::LAVACREATURE;
    *data->ticks_total = 0;
    DEV::Initialize(window, renderer);
    InitializeAudioSystem(&data->audio, data->arena_main);
    AssetManagement::LoadAllSFX(&data->audio);
    AssetManagement::LoadAllSprites(data->spriteBuffer, renderer);
    data->imGui_context = ImGui::GetCurrentContext();
    AssetManagement::LoadFont(renderer, "assets/fonts/ByteBounce.ttf", &data->font, 48);
    AssetManagement::LoadFont(renderer, "assets/fonts/Lost_in_orbit_final_version.ttf", &data->font_Game, 58);
    AssetManagement::LoadFont(renderer, "assets/fonts/Party_Confetti_Regular.ttf", &data->font_Old, 48);
    AssetManagement::LoadAllTilesets(data->tilesetBuffer, data->arena_images);
    
    SDL_Texture* blackfade = GetSprite(SPRITE_ID::black_1x1, data->spriteBuffer)->texture;
    SDL_SetTextureBlendMode(blackfade, SDL_BLENDMODE_BLEND);
    InitializeGame(&data->scenes.gameplay, data->arena_levels, data->tilesetBuffer);
    InitializeMenu(&data->scenes.mainMenu, data->spriteBuffer, &data->font, data->arena_main);
    PlaySong(SONG_ID::THEME);
    ChangeScene(data, SCENE_TYPES::MAINMENU);
  }
  
  void StartLevel(Gameplay* gameplay, Arena* arena_commands, Arena* arena_entities, Input* input){
    ResetCommandBuffer(gameplay->commandBuffer);
    Reset(arena_commands);
    input->currentMoveInput = {0, 0};
    input->queuedMoveInput = {0, 0};
    resetCells(GetCurrentLevel(gameplay));
    CreateEntities(&gameplay->levels[gameplay->currentLevelIndex], arena_entities);
    gameplay->lavaCreatureIntoLava = false;
    gameplay->lavaCreatureIntoLavaSoundTimer = 0;
    gameplay->lavaCreatureIntoLavaNextSound = 0;
  }
  
  void ChangeScene(GameData* data, SCENE_TYPES new_scene, bool animate){
    data->transition.level_warp = false;
    data->scenes.gameplay.pending_level = -1;
    speed_up = false;
    show_grid = false;
    show_controls = true;
    assert(new_scene != data->scene_current);
    data->scene_previous = data->scene_current;
    data->scene_current = new_scene;

    if (animate){
      data->transition.state = data->scene_previous == SCENE_TYPES::NONE ? Transition::FadeFrom : Transition::FadeTo;
    }
    else {
      data->transition.state = Transition::Inactive;
    }

    data->transition.fade_time_elapsed = 0;
    switch (data->scene_current) {
      case SCENE_TYPES::TITLESCREEN:
      data->transition.fade_time_duration = 1;
      break;          
      case SCENE_TYPES::MAINMENU:
      g_intro_ended = false;
        if (g_audioSystem->song_id != SONG_ID::THEME) {
          PlaySong(SONG_ID::THEME);
        }
      break;
      case SCENE_TYPES::GAME:{
        data->transition.fade_time_duration = 0.5f;
        Gameplay* gameplay = &data->scenes.gameplay;
        assert(gameplay->initialized);
        if(!g_keep_level){
          StartLevel(gameplay, data->arena_commands, data->arena_entities, &data->input);
          playBackgroundSong();
        }
        g_keep_level = false;
      break;
      }
      case SCENE_TYPES::LEVELSELECT:
        data->transition.fade_time_duration = 0.3f;
      ResetLevelSelect();
      break;
      case SCENE_TYPES::CREDITS:
      break;
      case SCENE_TYPES::NONE:
      assert(false);
      break;
    }
  }
  
  bool HandleEvents(GameData *data, SDL_Event event){
    DEV::ProcessEvents(&event);
    
    if(event.type != SDL_EVENT_KEY_DOWN){
      return true;
    }
    if(event.key.key == SDLK_ESCAPE && data->scene_current != SCENE_TYPES::GAME && data->scene_current != SCENE_TYPES::LEVELSELECT && !VideoIsPlaying()){
      return false;
    }
    
    return true;
  }
  
  void UpdateTitlescreen(TitleScreen* titlescreen, const float dt){
  }
  static const int PAUSE_BUTTON_COUNT = 4;
  static Button g_pause_buttons[PAUSE_BUTTON_COUNT];
  static bool g_pause_ready = false;
  static float g_pause_w = SCREEN_WIDTH;
  static float g_pause_h = SCREEN_HEIGHT;
  
  static void InitPauseButtons(GameData* data){
    if(g_pause_ready) return;
    const ButtonType types[PAUSE_BUTTON_COUNT] = {ButtonType::RESUME, ButtonType::MAIN_MENU, ButtonType::MAP, ButtonType::QUIT};
    for(int i = 0; i < PAUSE_BUTTON_COUNT; i++){
      SetupButton(&g_pause_buttons[i], types[i], data->spriteBuffer, {0, 0, 300, 0}, Alignment::Centered, nullptr, nullptr);
    }
    g_pause_ready = true;
  }
  
  static void LayoutPauseButtons(){
    for(int i = 0; i < PAUSE_BUTTON_COUNT; i++){
      if(g_pause_buttons[i].type == ButtonType::MAP){
        g_pause_buttons[i].is_active = completed_tutorial;
      }
    }

    const int visible = GetActiveButtonCount(g_pause_buttons, PAUSE_BUTTON_COUNT);
    const float spacing = g_pause_buttons[0].rect.h + 20.0f;
    int slot = 0;
    for(int i = 0; i < PAUSE_BUTTON_COUNT; i++){
      Button* b = &g_pause_buttons[i];
      if(!b->is_active) continue;
        b->rect.x = g_pause_w / 2.0f - b->rect.w / 2.0f;
        b->rect.y = g_pause_h / 2.0f + (slot - (visible - 1) / 2.0f) * spacing - b->rect.h / 2.0f;
        slot++;
    }
  }
  
  static void PressPauseButton(Button* button, GameData* data){
    PlaySFX(SFX_ID::UI_BUTTON_PRESSED);
    switch(button->type){
      case ButtonType::RESUME:
      data->scenes.gameplay.paused = false;
        muffleSong(data->scenes.gameplay.paused);
      break;
      case ButtonType::MAIN_MENU:
      data->scenes.gameplay.paused = false;
      ChangeScene(data, SCENE_TYPES::MAINMENU);
        muffleSong(data->scenes.gameplay.paused);
        PlaySong(SONG_ID::THEME);
      break;
      case ButtonType::MAP:
      data->scenes.gameplay.paused = false;
      ChangeScene(data, SCENE_TYPES::LEVELSELECT);
      break;
      case ButtonType::QUIT:
      data->running = false;
      break;
      default:
      break;
    }
  }
  
  static void UpdatePauseMenu(GameData* data){
    Input* input = &data->input;
    int& index = data->scenes.gameplay.pause_index;
    InitPauseButtons(data);
    LayoutPauseButtons();
    
    if(input->mouse_magnitude > 0.1){
      for(int i = 0; i < PAUSE_BUTTON_COUNT; i++){
        if(IsHoveredOver(&g_pause_buttons[i], input->mouse_x, input->mouse_y)){
          index = i;
          break;
        }
      }
    }
    if(KeyPressed(input, SDL_SCANCODE_UP)){
      do{ index = (index - 1 + PAUSE_BUTTON_COUNT) % PAUSE_BUTTON_COUNT; }
      while(!g_pause_buttons[index].is_active);
    }
    if(KeyPressed(input, SDL_SCANCODE_DOWN)){
      do{ index = (index + 1) % PAUSE_BUTTON_COUNT; }
      while(!g_pause_buttons[index].is_active);
    }

    // Checks is the button has already been selected or not. And if not, then play SELECTED sound effect
    if (index != data->scenes.gameplay.previous_pause_button_index) {
      PlaySFX(SFX_ID::UI_BUTTON_SELECT);
      data->scenes.gameplay.previous_pause_button_index = index;
    }

    Button* selected = &g_pause_buttons[index];
    bool clicked = MousePressed(input, MouseButtons::LEFT) && IsHoveredOver(selected, input->mouse_x, input->mouse_y);
    if(KeyPressed(input, SDL_SCANCODE_RETURN) || clicked){
      PressPauseButton(selected, data);
    }
  }
  
  static void DrawPauseMenu(GameData* data, SDL_Renderer* renderer, float w, float h){
    g_pause_w = w;
    g_pause_h = h;
    InitPauseButtons(data);
    LayoutPauseButtons();
    int index = data->scenes.gameplay.pause_index;
    
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 160);
    SDL_FRect full = {0, 0, w, h};
    SDL_RenderFillRect(renderer, &full);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    
    for(int i = 0; i < PAUSE_BUTTON_COUNT; i++){
      Button* b = &g_pause_buttons[i];
      if(!b->is_active) continue;
      if(b->is_dynamic){
        RenderButton_Dynamic(b, i == index, renderer);
      }
      else{
        RenderButton(b, i == index, renderer);
      }
    }
  }
  enum class QueueActionResult {Nothing, Move, MoveFailed};
  
  QueueActionResult QueueAction(Gameplay* gameplay, LevelData* level, Arena* arena_scratch, Position input, bool isSliding){
    Entity* entity = GetActiveEntity(gameplay);

    if (entity == nullptr) return QueueActionResult::Nothing;
    
    if(!HasBehaviour(entity, (Behaviour)(RESPOND_TO_INPUT | CAN_MOVE))){
      return QueueActionResult::Nothing;
    }
    
    int xDir = input.x;
    int yDir = input.y;
    
    Direction new_facing = DirectionFromXY(xDir, yDir);
    if(new_facing != entity->facing_current){ 
      RotateCommand rotate(entity, entity->facing_current, new_facing);
      Queue(gameplay->commandBuffer, rotate);
    }
    
    if(!IsActing(entity)){
      if(HasBehaviour(entity, Behaviour::IS_PLAYER) && IsLava(entity->x + xDir, entity->y + yDir, level)){
        return QueueActionResult::MoveFailed;   // shakes the character like any blocked move
        }
      bool moved = TryMove(entity, level, gameplay->commandBuffer, xDir, yDir, entity->strength);
      if(moved){
        MoveSlime(arena_scratch, level, gameplay->commandBuffer, xDir, yDir);
        // TODO: Find out what sound effect is now used for moving
        // PlaySFX(SFX_ID::JUMP);
        bool shapeChanged = false;
        MoveSlime(arena_scratch, level, gameplay->commandBuffer, xDir, yDir, entity);

        // if (shapeChanged && isSliding){
        //   CancleQueue(gameplay->commandBuffer, level);
        //   return QueueActionResult::MoveFailed;
        // }
        return QueueActionResult::Move;
      }
      else if (TryShuffle(level, gameplay->commandBuffer, xDir, yDir)){
        PlaySFX(SFX_ID::SLIME_SHUFFLE,0.9,randomPitch());
        return QueueActionResult::Move;
      }
      return QueueActionResult::MoveFailed;
    }
    return QueueActionResult::Nothing;
  }

  Position GetMoveInputPressed(Input* input, bool& hasMoveInput){
    if(KeyPressed(input, SDL_SCANCODE_RIGHT) || KeyPressed(input, SDL_SCANCODE_D)){
      hasMoveInput = true;
      return {1, 0};
    }
    else if(KeyPressed(input, SDL_SCANCODE_LEFT) || KeyPressed(input, SDL_SCANCODE_A)){
      hasMoveInput = true;
      return {-1, 0};
    }
    else if(KeyPressed(input, SDL_SCANCODE_UP) || KeyPressed(input, SDL_SCANCODE_W)){
      hasMoveInput = true;
      return {0, -1};
    }
    else if(KeyPressed(input, SDL_SCANCODE_DOWN) || KeyPressed(input, SDL_SCANCODE_S)){
      hasMoveInput = true;
      return {0, 1};
    }
    hasMoveInput = false;
    return {0, 0};
  };

  Position GetMoveInputHeld(Input* input, bool& hasMoveInput){
    if(KeyHeld(input, SDL_SCANCODE_RIGHT) || KeyHeld(input, SDL_SCANCODE_D)){
      hasMoveInput = true;
      return {1, 0};
    }
    else if(KeyHeld(input, SDL_SCANCODE_LEFT) || KeyHeld(input, SDL_SCANCODE_A)){
      hasMoveInput = true;
      return {-1, 0};
    }
    else if(KeyHeld(input, SDL_SCANCODE_UP) || KeyHeld(input, SDL_SCANCODE_W)){
      hasMoveInput = true;
      return {0, -1};
    }
    else if(KeyHeld(input, SDL_SCANCODE_DOWN) || KeyHeld(input, SDL_SCANCODE_S)){
      hasMoveInput = true;
      return {0, 1};
    }
    hasMoveInput = false;
    return {0, 0};
  }

  bool GetPlayerSlipping(Gameplay* gameplay, Memory::Arena* arena_scratch){
    LevelData* level = GetCurrentLevel(gameplay);
    Entity* player = GetActiveEntity(gameplay);
    if (!IsSlippery(player->x, player->y, level)) return false;

    Entity** connectedSlimes = nullptr;
    int connectedCount = 0;
    GetConnectedSlimesTo(player, level, arena_scratch, &connectedSlimes, connectedCount);

    bool anyPartOnNotSlippery = false;
    for (int i = 0; i < connectedCount; i++){
      Entity* slime = connectedSlimes[i];
      if (IsWalkable(slime->x, slime->y, level) && !IsSlippery(slime->x, slime->y, level)){
        anyPartOnNotSlippery = true;
        break;
      }
    }

    return !anyPartOnNotSlippery;
  }

  void Move(Gameplay* gameplay, Memory::Arena* arena_scratch, Input* input, Position moveInput, bool isSliding){    
    LevelData* level = GetCurrentLevel(gameplay);
    CommandBuffer* commandBuffer = gameplay->commandBuffer;
    QueueActionResult result = QueueAction(gameplay, level, arena_scratch, moveInput, isSliding);
    
    switch (result) {
      case QueueActionResult::Nothing:
      break;
    case QueueActionResult::Move:{
      Flush(commandBuffer, level);
      for(int i = 0; i < level->entityCount; i++){
        if(level->entityBuffer[i].id == ENTITY_ID::SLIME){
          level->entityBuffer[i].entity_anim_state = 0;  // interrupt the slime animation on any new move
        }
      }   
      input->currentMoveInput = moveInput;
      commandBuffer->timestamp++;
      break;}
      case QueueActionResult::MoveFailed:{
      Entity* active = GetActiveEntity(gameplay);
      if(active->shake_cooldown <= 0){
        active->shake_duration = SHAKE_DURATION;
        active->shake_cooldown = SHAKE_DURATION + SHAKE_COOLDOWN;
      }
      break;}
    }
  }

  // TODO clean up unused functions.

  void UpdateGame(Gameplay* gameplay, Input* input, Arena* arena_scratch, Arena* arena_commands, Arena* arena_entities, const float dt){
    UpdateAudio(g_audioSystem);
    completed_tutorial = gameplay->levelCompleted[last_tutorial_level];
    if(KeyPressed(input, SDL_SCANCODE_R)){
      LevelData* lvl = GetCurrentLevel(gameplay);
      CommandBuffer* buffer = gameplay->commandBuffer;
      bool nothing_to_reset = buffer->index == 0 || buffer->allCommands[buffer->index - 1].command.type == CMD_TYPE::RESET_LEVEL;
        bool busy = false;
        for(int i = 0; i < lvl->entityCount; i++){
        if(lvl->entityBuffer[i].active && IsActing(&lvl->entityBuffer[i])){ busy = true; break; }
        }
        if(!busy){
          if(!nothing_to_reset){
            ResetLevelCommand reset(buffer->index);
            Push(buffer, reset, GetCurrentLevel(gameplay));
            buffer->timestamp++;
          }
  }
      return;
    }
    float speed_factor;
    if (KeyPressed(input, SDL_SCANCODE_SPACE)){
      speed_up = !speed_up;
    }
    if(speed_up == true){
      speed_factor = SPEED_UP_MULTIPLIER;
    }
    else{
      speed_factor = 1.0;
    }
    
    float move_speed = MOVE_SPEED * speed_factor;
    
    bool are_entities_acting = false;
    LevelData *level = GetCurrentLevel(gameplay);
    CommandBuffer* commandBuffer = gameplay->commandBuffer;
    Entity* entityBuffer = level->entityBuffer;
    for (int i = 0; i < level->entityCount; i++){
      if(entityBuffer[i].shake_duration > 0) entityBuffer[i].shake_duration -= dt;
      if(entityBuffer[i].shake_cooldown > 0) entityBuffer[i].shake_cooldown -= dt;
    }
    
    for (int i = 0; i < level->entityCount; i++){
      if(IsActing(&entityBuffer[i])){
        are_entities_acting = true;
        break;
      }
    }
    
    if(KeyPressed(input, SDL_SCANCODE_Z) || KeyHeld_ForTime(input, SDL_SCANCODE_Z, UNDO_REPEAT_TIME / (speed_factor * 2))){
      ResetKeyHeldTime(input, SDL_SCANCODE_Z);
      if(KeyHeld(input, SDL_SCANCODE_LSHIFT)){
        Redo(commandBuffer, GetCurrentLevel(gameplay));
      }
      else{
        Undo(commandBuffer, GetCurrentLevel(gameplay));
      }
    }

    if (KeyPressed(input, SDL_SCANCODE_M)) {
      g_audioSystem->isMuted = muteSong(g_audioSystem->isMuted);
    }

    bool hasMoveInputToQueue;
    Position moveInputToQueue = GetMoveInputPressed(input, hasMoveInputToQueue);
    bool hasMoveInputQueued = input->queuedMoveInput.x != 0 || input->queuedMoveInput.y != 0;
    bool sameAsCurrent =
      moveInputToQueue.x == input->currentMoveInput.x &&
      moveInputToQueue.y == input->currentMoveInput.y;
    if (hasMoveInputToQueue && !hasMoveInputQueued && !sameAsCurrent){
      input->queuedMoveInput = moveInputToQueue;
    }
    
    if(level->goalCount > 0){
      int goals_reached = 0;
      for (int i = 0; i < level->goalCount; i++) {
        Goal goal = level->goals[i];
        Entity* entity = GetEntity(level, goal.x, goal.y);
        if(entity == nullptr){
          break;
        }
        else if(HasBehaviour(entity, Behaviour::IS_PLAYER)){
          goals_reached++;
        }
      }
      if(goals_reached == level->goalCount && !are_entities_acting){
        int done = gameplay->currentLevelIndex;
        if(!gameplay->levelCompleted[done]){
          gameplay->levelCompleted[done] = true;
          SaveProgress(gameplay);
        }
      }
      if(goals_reached == level->goalCount && !are_entities_acting
        && gameplay->pending_level < 0
        && gameplay->currentLevelIndex + 1 < gameplay->loadedLevelCount){
        PlaySFX(SFX_ID::GOAL);
        gameplay->pending_level = gameplay->currentLevelIndex + 1;
      return;
}     
    }
    
    for (int i = 0; i < level->entityCount; i++){
      Entity* entity = &entityBuffer[i];
      if(!entity->active) continue;
      if(entity->action == Actions::NONE) continue;
      entity->progress_01 += move_speed * dt;
    }

    bool entityHasNoLongerActing = false;
    bool playerFell = false;
    bool lavaCreatureMelted = false;
    bool slimeMelted = false;
    for (int i = 0; i < level->entityCount; i++){
      Entity* entity = &entityBuffer[i];
      if (!entity->active) continue;
      if(entity->progress_01 >= 1){
        // TODO: Remove unused behaviour::IS_PUSHING
        // if(HasBehaviour(entity, Behaviour::IS_PUSHING)){
        //   RemoveBehaviour(entity, Behaviour::IS_PUSHING);
        // }

        switch (entity->action) {
          case Actions::NONE:
          case Actions::MOVING:
            break;
          case Actions::MELTING:{
            switch (entity->id) {
            case ENTITY_ID::SLIME:
              slimeMelted = true;
              break;
            case ENTITY_ID::LAVACREATURE:
              lavaCreatureMelted = true;
              LavaCreatureFinishMelting(entity, level, commandBuffer);
              break;
            case ENTITY_ID::TEST_ENTITY:
            case ENTITY_ID::PLAYER:
              break;
            }
          }
          case Actions::FALLING:{  
            RemoveCommand remove(i, entity->x, entity->y, entity->behaviour, entity->id);
            Push(commandBuffer, remove, level);
            break;}
        }

        entityHasNoLongerActing = true;        
      }
    }

    if (slimeMelted)        PlaySFX(SFX_ID::SIZZLE_SLIME_MELTING, 0.75f);
    if (lavaCreatureMelted) PlaySFX(SFX_ID::LAVA_CREATURE_IN_LAVA, 0.8f);

    for (int i = 0; i < level->entityCount; i++){
      Entity* entity = &entityBuffer[i];
      if (!entity->active) continue;
      if(entity->progress_01 >= 1){
        entity->action = Actions::NONE;
        entity->x = entity->x_next;
        entity->y = entity->y_next;
        entity->facing_previous = entity->facing_current;
        entity->progress_01 = 0;
      }
    }

    // TODO: Some way handle undoing/resetting while we are acting out the simulated actions. 
    if (entityHasNoLongerActing){
      Action &action = gameplay->currentAction;
      action.currentStep++;

      int stepLength = 0;
      AnyCommand *stepActions = action.actionBuffer->GetStep(action.currentStep, stepLength);

      for (int i = 0; i < stepLength; i++) {
        AnyCommand& command = stepActions[i];
        command.command.timestamp = commandBuffer->timestamp;
        Queue(commandBuffer, command);
      }

      // TODO: Readd sounds
      if (stepLength > 0){
        Flush(commandBuffer, level);
      }

      return;
    }

    int player_count = 0;
    for (int i = 0; i < level->entityCount; i++) {
      if(entityBuffer[i].active == false){
        continue;
      }
      if(HasBehaviour(&level->entityBuffer[i], (Behaviour)(IS_PLAYER))){
        player_count++;
      }
    }
            
    if(are_entities_acting){
      return;
    }
    
    Position moveInput = input->queuedMoveInput;
    bool hasMoveInput = moveInput.x != 0 || moveInput.y != 0;
    if (!hasMoveInput){
      moveInput = GetMoveInputHeld(input, hasMoveInput);
      if (!hasMoveInput) return;
    }
    else {
      input->queuedMoveInput = {0, 0};
    }

    ActionBuffer actions = TakeInput(arena_scratch, level, commandBuffer, GetActiveEntity(gameplay), moveInput.x, moveInput.y);

    if (actions.index == 0){
      Entity* active = GetActiveEntity(gameplay);
      if(active->shake_cooldown <= 0){
        active->shake_duration = SHAKE_DURATION;
        active->shake_cooldown = SHAKE_DURATION + SHAKE_COOLDOWN;
      }
      return;
    }

    // TODO: Reimplement movefailed with SFX_ID::SOLID_BLOCK
    Action& currentAction = gameplay->currentAction;
    currentAction.StoreActionBuffer(actions);

    int stepLength = 0;
    AnyCommand *stepActions = actions.GetStep(0, stepLength);
    commandBuffer->timestamp++;

    for (int i = 0; i < stepLength; i++) {
      AnyCommand& command = stepActions[i];
      command.command.timestamp = commandBuffer->timestamp;
      Queue(commandBuffer, command);
    }

    if (stepLength > 0){
      Flush(commandBuffer, level);
    }

    // Interrupt movement animations
    for(int i = 0; i < level->entityCount; i++){
      ENTITY_ID id = level->entityBuffer[i].id;
      if(id == ENTITY_ID::SLIME || id == ENTITY_ID::PLAYER || id == ENTITY_ID::LAVACREATURE){
        level->entityBuffer[i].entity_anim_state = 0;  // interrupt/restart the move animation on every new move
      }
    }
    input->currentMoveInput = moveInput;

    // TODO: Put this everywhere where it may need to be.
    /*gameplay->lavaCreatureIntoLava =
        HasTile(3, level)
        || HasTile(31, level)
        || HasTile(32, level)
        || HasTile(33, level)
        || HasTile(34, level);*/
  }  
  
  void Update(GameData* data,float dt){
    TitleScreen* titlescreen = &data->scenes.titlescreen;
    Gameplay* gameplay = &data->scenes.gameplay;
    EditorData* editorData = &data->editor_data;
    Transition* transition = &data->transition;
    
    // "Freezes" the game when paused my making animations and movement of background assets pause
    bool is_paused = data->scene_current == SCENE_TYPES::GAME && gameplay->paused;
    if(!is_paused){
      bool speeding_up = data->scene_current == SCENE_TYPES::GAME &&
      data->input.keys_current[SDL_SCANCODE_SPACE];
      *data->ticks_total += speeding_up ? SPEED_UP_MULTIPLIER : 1;
    }
    
    if(KeyPressed(&data->input, SDL_SCANCODE_F1)){
      editorData->showDevPanel = !editorData->showDevPanel;
    }
    if(KeyPressed(&data->input, SDL_SCANCODE_F2)){
      editorData->edit_level = !editorData->edit_level;
    }
    if(KeyPressed(&data->input, SDL_SCANCODE_TAB)){
      show_grid = !show_grid;
    }
    if(KeyPressed(&data->input, SDL_SCANCODE_C)){
      show_controls = !show_controls;
    }
    if(KeyPressed(&data->input, SDL_SCANCODE_BACKSPACE)){
      if (data->scene_current != SCENE_TYPES::GAME) ChangeScene(data, SCENE_TYPES::GAME, false);
      gameplay->currentLevelIndex = LEVEL_COUNT - 1;
      StartLevel(gameplay, data->arena_commands, data->arena_entities, &data->input);
    }
    if(editorData->edit_level){
      EDITOR::Update(&editorData->editor, &data->input, GetCurrentLevel(gameplay), gameplay->commandBuffer);
    }
    if(KeyPressed(&data->input, SDL_SCANCODE_5)){
      ChangeScene(data, SCENE_TYPES::TITLESCREEN);
      return;
    }
    if (KeyPressed(&data->input, SDL_SCANCODE_N)) {
      enableAllSoundEffects();
    }
    // This whole code block under me seems to be broke. Need to check up on it later when I have the time
    if (gameplay->lavaCreatureIntoLava) {
      gameplay->lavaCreatureIntoLavaSoundTimer += dt;
      if (gameplay->lavaCreatureIntoLavaNextSound == 0) {
        gameplay->lavaCreatureIntoLavaNextSound = distribution(rng);
      }
      if (gameplay->lavaCreatureIntoLavaSoundTimer >= gameplay->lavaCreatureIntoLavaNextSound) {
        PlaySFX(SFX_ID::ALIEN_AAH,0.5f,randomPitch());
        printf("Alien shows it's content at %f\n", gameplay->lavaCreatureIntoLavaSoundTimer);
        gameplay->lavaCreatureIntoLavaSoundTimer = 0;
        gameplay->lavaCreatureIntoLavaNextSound = distribution(rng);
      }
    } else {
    }

    if(transition->state != Transition::Inactive){
      transition->fade_time_elapsed += dt;
      if(transition->fade_time_elapsed >= transition->fade_time_duration){
        transition->fade_time_elapsed = 0;
        switch (transition->state) {
          case Transition::Inactive:
          break;
          case Transition::FadeTo:
            transition->state = Transition::FadeFrom;
          if(transition->level_warp && gameplay->pending_level >= 0){
            gameplay->currentLevelIndex = gameplay->pending_level;
            gameplay->pending_level = -1;
            StartLevel(gameplay, data->arena_commands, data->arena_entities, &data->input);
          }
          break;
          case Transition::FadeFrom:
            transition->state = Transition::Inactive;
            transition->level_warp = false;
          break;
        }
      }
    }
    
    switch(data->scene_current){
      case SCENE_TYPES::TITLESCREEN:
      UpdateTitlescreen(titlescreen, dt);
      if(AnyKeyPressed(&data->input)){
        if(transition->state == Transition::FadeTo || transition->state == Transition::Inactive){
          ChangeScene(data, SCENE_TYPES::GAME);
        } 
      }
      break;
      case SCENE_TYPES::MAINMENU:
  if(VideoIsPlaying()){
    VideoUpdate(dt);
    if(KeyPressed(&data->input, SDL_SCANCODE_SPACE)) VideoStop();
    if(!VideoIsPlaying()){
      seen_intro = true;
      SaveProgress(gameplay);
      g_intro_ended = true;
      gameplay->currentLevelIndex = GetTutorialStartLevel(gameplay);
      gameplay->paused = false;
      g_keep_level = false;
      ChangeScene(data, SCENE_TYPES::GAME);
    }
  }
  else{
    UpdateMenu(data);
    Paused = false;
  }
  break;
      case SCENE_TYPES::GAME:
        if(gameplay->pending_level >= 0 && !transition->level_warp){
          transition->level_warp = true;
          transition->state = Transition::FadeTo;
          transition->fade_time_elapsed = 0;
          transition->fade_time_duration = 0.9f;
  }
      if(KeyPressed(&data->input, SDL_SCANCODE_ESCAPE) && !transition->level_warp){
        gameplay->paused = !gameplay->paused;
        muffleSong(gameplay->paused);
        gameplay->pause_index = 0;
      }
      if(gameplay->paused){ UpdatePauseMenu(data); }
      else if(!transition->level_warp){ 
        UpdateGame(gameplay, &data->input, data->arena_scratch, data->arena_commands, data->arena_entities, dt); }
      break;
      case SCENE_TYPES::CREDITS:
      break;
      case SCENE_TYPES::LEVELSELECT:{
        if(transition->state == Transition::FadeTo) break;
        int picked = UpdateLevelSelect(&data->input, LEVELS, LEVEL_COUNT, gameplay->levelCompleted);
        if(picked == LEVELSELECT_BACK){
          SCENE_TYPES back = data->scene_previous;
          g_keep_level = (back == SCENE_TYPES::GAME);
          ChangeScene(data, back);
          muffleSong(data->scenes.gameplay.paused);
        }
        else if(picked >= 0){
          gameplay->currentLevelIndex = picked;
          gameplay->paused = false;
          g_keep_level = false;
          ChangeScene(data, SCENE_TYPES::GAME);
        }
        break;}
      case SCENE_TYPES::NONE:
      assert(false);
      break;
    }
  } 
  
  static void DrawGrid(GameData* data, SDL_Renderer* renderer){
    LevelData* level = GetCurrentLevel(&data->scenes.gameplay);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 120); // color of the outline (r,g,b,alpha)
    
    const float size = camera::TileSize();
    const float gap = size * 0; // gap between the tile edge and the square
    const float border = (size / TILE_SIZE_PX_RAW) / 2.5f;
    
    const float inner = size - 2 * gap;   // side length of the square
    
    for(int gx = 0; gx < level->w; gx++){
      for(int gy = 0; gy < level->h; gy++){
        
        float x = gx;
        float y = gy;
        camera::GridToWorld(&x, &y, level);
        x += gap;
        y += gap;
        
        SDL_FRect top    = {x, y, inner, border};
        SDL_FRect bottom = {x, y + inner - border, inner, border};
        SDL_FRect left   = {x, y + border, border, inner - 2 * border};
        SDL_FRect right  = {x + inner - border, y + border, border, inner - 2 * border};
        SDL_RenderFillRect(renderer, &top);
        SDL_RenderFillRect(renderer, &bottom);
        SDL_RenderFillRect(renderer, &left);
        SDL_RenderFillRect(renderer, &right);
      }
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
  }

static void DrawControls(GameData* data, SDL_Renderer* renderer, int w, int h){
  static const char* text = "ESC: Pause   Z: Undo   R: Reset";
  FontAtlas* font = &data->font_Game;

  float text_w = 0;
  for(const char* c = text; *c != STOP_CHAR; c++){
    text_w += font->glyphs[*c].atlasPosition.w;
  }
  const float glyph_h = font->glyphs['H'].atlasPosition.h;

  const float margin = w * 0.01f;  
  float scale = (w * 0.96f) / text_w;  // float is % of screen thats filled
  scale = std::min(scale, (h * 0.04f) / glyph_h); // float is % of screen height the text scale can be

  float x = margin;
  float y = h - h * 0.01f - glyph_h * scale; // float is % of screen height the text is position upwards from bottom of screen
  RenderText(font, text, renderer, nullptr, x, y, Alignment::Left, scale);
}
  
  void DrawScene(GameData* data, SCENE_TYPES scene, SDL_Renderer* renderer){
    switch(scene){
      case SCENE_TYPES::TITLESCREEN:
      RenderSprite_World(data->scenes.titlescreen.background, renderer, &data->camera, 0, 0);
      break;
      case SCENE_TYPES::MAINMENU:{
        if(VideoIsPlaying()) VideoDraw(renderer);
        else if(g_intro_ended){
          SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
          SDL_RenderClear(renderer);
        }
        else DrawMenu(&data->scenes.mainMenu, renderer, data->spriteBuffer, &data->input, data->ticks_total);
      break;}
      case SCENE_TYPES::GAME:{
        int idx = data->scenes.gameplay.currentLevelIndex;
        int upscale = (idx >= 0 && idx < LEVEL_COUNT) ? LEVELS[idx].upscale : UPSCALE_FACTOR;
        camera::SetTileSize((float)(TILE_SIZE_PX_RAW * upscale));
        Sprite* level_background = GetSprite(SPRITE_ID::Space_Test_Background, data->spriteBuffer);
        int w, h;
        SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
        float ticks = (float)(*data->ticks_total) / FPS;   // freezes while paused
        
        float scale = std::max((float)w / level_background->width, (float)h / level_background->height) / UPSCALE_FACTOR;
        scale *= 1.02f; // 2% scale up so the ripple effect doesn't show the edges of the background sprite
        SHADERS::BeginRipple(renderer, 0, {ticks, 0.004f, 3.0f, 1.2f, 0.0f});
        RenderSprite_World(level_background, renderer, nullptr, w / 2.0f, h / 2.0f, scale);
        SHADERS::EndRipple(renderer);
        
        Sprite* background_asset = GetSprite(SPRITE_ID::Background_Asteroid_1, data->spriteBuffer);
        Sprite* background_asset_2 = GetSprite(SPRITE_ID::Background_Asteroid_2, data->spriteBuffer);
        Sprite* speed_up_sprite = GetSprite(SPRITE_ID::Speed_Up, data->spriteBuffer);
        float asset_scale_background_asset = std::max((float)w / background_asset->width, (float)h / background_asset->height) / (UPSCALE_FACTOR*2.2);
        float asset_scale_background_asset_2 = std::max((float)w / background_asset_2->width, (float)h / background_asset_2->height) / (UPSCALE_FACTOR*2.2);
        float asteroid_speed = 0.007f;
        
        float background_asset_x = -0.15f + fmodf(ticks * asteroid_speed, 1.4f);
        float background_asset_y = 0.3f;
        SHADERS::BeginRipple(renderer, 1, {ticks, 0.01f, 2.0f, 0.6f, 1.0f});
        RenderSprite_World(background_asset, renderer, nullptr, w * background_asset_x, h * background_asset_y, asset_scale_background_asset);
        SHADERS::EndRipple(renderer);
        
        float background_asset_2_x = 1.15f - fmodf(ticks * asteroid_speed, 1.4f);
        float background_asset_2_y = 0.8f;
        SHADERS::BeginRipple(renderer, 2, {ticks, 0.01f, 2.0f, 0.6f, 3.0f});
        RenderSprite_World(background_asset_2, renderer, nullptr, w * background_asset_2_x, h * background_asset_2_y, asset_scale_background_asset_2);
        SHADERS::EndRipple(renderer);
        
        RenderLevel(data, renderer);
        RenderEntities(data, renderer);
        
        int level_index = data->scenes.gameplay.currentLevelIndex;

        if (!data->scenes.gameplay.paused){
          if (speed_up == true)
          {
            RenderSprite_World(speed_up_sprite, renderer, nullptr, w * 0.95f, h * 0.92f, asset_scale_background_asset/5);
          }
          
        if(level_index >= 0 && level_index < LEVEL_COUNT && !IsStringEmpty(LEVELS[level_index].text)){
          RenderText(&data->font_Game, LEVELS[level_index].text, renderer, nullptr, w / 2.0f, h * 0.1f, Alignment::Centered);       
        }

      }

      if (!data->scenes.gameplay.paused){
        DrawControls(data, renderer, w, h);
      }
      
        
      if(data->scenes.gameplay.paused){
         DrawPauseMenu(data, renderer, (float)w, (float)h);
          RenderText(&data->font_Game, "Arrow keys/WASD: Movement", renderer, nullptr, 50, h * 0.05f, Alignment::Left);
          RenderText(&data->font_Game, "Z: Undo", renderer, nullptr, 50, h * 0.10f, Alignment::Left);
          RenderText(&data->font_Game, "Shift + Z: Redo", renderer, nullptr, 50, h * 0.15f, Alignment::Left);
          RenderText(&data->font_Game, "R: Reset", renderer, nullptr, 50, h * 0.20f, Alignment::Left);
          RenderText(&data->font_Game, "Space: Speed up", renderer, nullptr, 50, h * 0.25f, Alignment::Left);
          RenderText(&data->font_Game, "TAB: Show grid", renderer, nullptr, 50, h * 0.30f, Alignment::Left);
      }

      if(show_grid && !data->scenes.gameplay.paused){
        DrawGrid(data, renderer);
      }
      break;}
      case SCENE_TYPES::LEVELSELECT:
      DrawLevelSelect(data, renderer, LEVELS, LEVEL_COUNT);
      break;
      case SCENE_TYPES::CREDITS:
      break;
      case SCENE_TYPES::NONE:
      assert(false);
      break;
    }
  }
    
    static SDL_Texture* g_scene_tex = nullptr;
static int g_scene_w = 0, g_scene_h = 0;

static bool LevelHasPlayer(LevelData* level){
  for(int i = 0; i < level->entityCount; i++){
    Entity* e = &level->entityBuffer[i];
    if(e->active && e->id == ENTITY_ID::PLAYER) return true;
  }
  return false;
}

static bool DrawWarpedScene(GameData* data, SDL_Renderer* renderer, int w, int h){
  LevelData* level = GetCurrentLevel(&data->scenes.gameplay);
  
  if(!LevelHasPlayer(level)){
    return false;
  }
  
  if(g_scene_tex == nullptr || g_scene_w != w || g_scene_h != h){
    if(g_scene_tex) SDL_DestroyTexture(g_scene_tex);
    g_scene_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
    g_scene_w = w; g_scene_h = h;
  }
  if(g_scene_tex == nullptr) return false;

  SDL_SetRenderTarget(renderer, g_scene_tex);
  SDL_SetRenderDrawColor(renderer, 120, 70, 120, 255);
  SDL_RenderClear(renderer);
  DrawScene(data, data->scene_current, renderer);
  SDL_SetRenderTarget(renderer, nullptr);

  float t = data->transition.fade_time_elapsed / data->transition.fade_time_duration;
  float progress = data->transition.state == Transition::FadeTo ? t : 1.0f - t;
  progress = progress * progress * (3.0f - 2.0f * progress); 

  float cx = 0.5f, cy = 0.5f;

  Entity* player = nullptr;
  for(int i = 0; i < level->entityCount; i++){
    Entity* e = &level->entityBuffer[i];
    if(e->active && e->id == ENTITY_ID::PLAYER){ player = e; break; }
  }

  if(player != nullptr || level->goalCount > 0){
    float x = player ? player->x : level->goals[0].x;
    float y = player ? player->y : level->goals[0].y;
    camera::GridToWorld(&x, &y, level);
    x += TILE_SIZE_PX_SCALED / 2.0f - data->camera.camera_x;
    y += TILE_SIZE_PX_SCALED / 2.0f - data->camera.camera_y;
    cx = x / w;
    cy = y / h - 0.03f;
  }

  if(!SHADERS::BeginWarp(renderer, {progress, cx, cy, (float)w / h})) return false;
  SDL_RenderTexture(renderer, g_scene_tex, nullptr, nullptr);
  SHADERS::EndWarp(renderer);
  return true;
}

    void Draw(GameData* data, SDL_Renderer* renderer){
      
      DEV::PreDraw(data->imGui_context);
      int w, h;
      SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
      camera::SetScreenSize((float)w, (float)h);
      data->scenes.mainMenu.SetScreenSize((float)w, (float)h);
      camera::SetTileSize(TILE_SIZE_PX_SCALED);
      SDL_SetRenderDrawColor(renderer, 120, 70, 120, 255);
      SDL_RenderClear(renderer);
      bool warped = false;
      bool use_warp = data->transition.level_warp && data->transition.state != Transition::Inactive;
      if(use_warp && data->transition.state == Transition::FadeFrom && !LevelHasPlayer(GetCurrentLevel(&data->scenes.gameplay))){
      use_warp = false;
      }
      if(data->transition.level_warp && data->transition.state != Transition::Inactive){
      warped = DrawWarpedScene(data, renderer, w, h);
      }
      if(use_warp){
        warped = DrawWarpedScene(data, renderer, w, h);
      }

      if(!warped){
        switch(data->transition.state){                   
        case Transition::Inactive:
          DrawScene(data, data->scene_current, renderer);
        break;
        case Transition::FadeTo: {
          DrawScene(data, data->scene_previous, renderer);
          float alpha = data->transition.fade_time_elapsed / data->transition.fade_time_duration;
          RenderSprite_World(GetSprite(SPRITE_ID::black_1x1, data->spriteBuffer), renderer, &data->camera, 0, 0, w,alpha);
        break;
        }
        case Transition::FadeFrom:{
          DrawScene(data, data->scene_current, renderer);
          float alpha = 1 - data->transition.fade_time_elapsed / data->transition.fade_time_duration;
          RenderSprite_World(GetSprite(SPRITE_ID::black_1x1, data->spriteBuffer), renderer, &data->camera, 0, 0, w,alpha);
        break;
        }
      }
    }  
      
      DEV::Draw(data, renderer);
      SDL_RenderPresent(renderer);
    }
    
    void OnQuit(SDL_Renderer* renderer){
      SDL_DestroyRenderer(renderer);
      SHADERS::KillRipple(renderer);
      SHADERS::KillWarp(renderer);
    }
    
  }
