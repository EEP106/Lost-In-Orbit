#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <windows.h>
#include <fileapi.h>
#include <cstdio>
#include <fstream>
#include "SDL3/SDL_events.h"
#include "SDL3/SDL_init.h"
#include "SDL3/SDL_keyboard.h"
#include "SDL3/SDL_mouse.h"
#include "SDL3/SDL_render.h"
#include "SDL3/SDL_scancode.h"
#include "SDL3/SDL_stdinc.h"
#include "SDL3/SDL_timer.h"
#include "SDL3/SDL_log.h"
#include "SDL3/SDL_video.h"
#include "SDL_TTF/SDL_ttf.h"
#include "SDL3/SDL_gpu.h"
#include "command.h"
#include "common.h"
#include "arena.h"
#include "entity.h"
#include "gameState.h"
#include "input.h"
#include "spriteLibrary.h"

using namespace Memory;


SDL_Window* window;
SDL_Renderer* renderer;

Uint64 NOW = 0;
Uint64 PREV = 0;

constexpr const char* NAME_OF_DLL = "lost_in_orbit_game.dll";
constexpr const char* NAME_OF_TEMP_DLL = "lost_in_orbit_temp.dll";

typedef void (*Function_Initialize) (GameData* data, SDL_Window* window, SDL_Renderer* renderer);
typedef bool (*Function_HandleEvents) (GameData* data, SDL_Event event);
typedef void (*Function_Update) (GameData* data, float dt);
typedef void (*Function_Draw) (GameData* data, SDL_Renderer* renderer);
typedef void (*Function_OnQuit) (SDL_Renderer* renderer);

constexpr const char* NAME_OF_FUNC_INIT = "Initialize";
constexpr const char* NAME_OF_FUNC_HANDLE_EVENT = "HandleEvents";
constexpr const char* NAME_OF_FUNC_UPDATE = "Update";
constexpr const char* NAME_OF_FUNC_DRAW = "Draw";
constexpr const char* NAME_OF_FUNC_QUIT = "OnQuit";


struct DLL_INFO{
    HMODULE dll;
    FILETIME timestamp;
    Function_Initialize initialize;
    Function_HandleEvents handleEvents;
    Function_Update update;
    Function_Draw draw;
    Function_OnQuit quit;
};

FILETIME GetTimestamp(){
    WIN32_FIND_DATA data;
    HANDLE handle = FindFirstFile(NAME_OF_DLL, &data);
    FILETIME time_of_last_change = data.ftLastWriteTime;
    FindClose(handle);
    return time_of_last_change;
}

bool LoadDLL(DLL_INFO* info, int depth = 0){
    printf("loading dll \n");
    if(depth > 20){
        printf("failed to write temp DLL");
        return false;
    }
    bool success = CopyFile(NAME_OF_DLL, NAME_OF_TEMP_DLL, false);
    
    if(!success){
        DWORD error = GetLastError();
        printf(
            "CopyFile FAILED! Error: %lu\n",
            error
        );

        Sleep(50);
        return LoadDLL(info, depth + 1);   
    }
    
    info->dll = LoadLibrary(NAME_OF_TEMP_DLL);
    
    if(info->dll == nullptr){
        DWORD error = GetLastError();

        printf(
            "LoadLibrary FAILED! Error: %lu\n",
            error
        );
        printf("could not load dll");
        return false;
    }
    printf("DLL loaded successfully!\n");
    
    info->initialize = (Function_Initialize)GetProcAddress(info->dll, NAME_OF_FUNC_INIT);    
    info->handleEvents = (Function_HandleEvents)GetProcAddress(info->dll, NAME_OF_FUNC_HANDLE_EVENT);    
    info->update = (Function_Update)GetProcAddress(info->dll, NAME_OF_FUNC_UPDATE);    
    info->draw = (Function_Draw)GetProcAddress(info->dll, NAME_OF_FUNC_DRAW);    
    info->quit = (Function_OnQuit)GetProcAddress(info->dll, NAME_OF_FUNC_QUIT);    
    
    info->timestamp = GetTimestamp();
    
    return true;
}

void UnloadDLL(DLL_INFO* info){
    FreeLibrary(info->dll);
    info->dll = nullptr;
    DeleteFile(NAME_OF_TEMP_DLL);
}

void* AllocateGameMemory(){
    void* blob = malloc(GAME_MEMORY_ALLOWANCE);
    if(blob == nullptr){
        printf("fatal error: could not allocate memory");
        return nullptr;
    }
    
    printf("memory succesfully allocated \n");
    return blob;
}

void SDL_Setup(){
    SDL_Init(SDL_INIT_EVENTS);
    SDL_SetLogPriorities(SDL_LOG_PRIORITY_VERBOSE);
    TTF_Init();
    
    window = SDL_CreateWindow("lost in orbit", SCREEN_WIDTH, SCREEN_HEIGHT, SDL_WINDOW_RESIZABLE);
    
    SDL_GPUDevice* gpu_device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, nullptr);
    if(gpu_device != nullptr){
        renderer = SDL_CreateGPURenderer(gpu_device, window);
        if(renderer == nullptr){
            SDL_DestroyGPUDevice(gpu_device);
        }
    }
    if(renderer == nullptr){
        printf("GPU renderer unavailable (%s), using the default renderer \n", SDL_GetError());
        renderer = SDL_CreateRenderer(window, NULL);
    }
}

void CalculateDeltaTime(float* dt, float scaler){
    NOW = SDL_GetTicksNS();
    *dt = NOW - PREV;
    *dt = SDL_NS_TO_SECONDS(*dt);
    *dt *= scaler;
    if(*dt > 0.1f) *dt = 0.1f;
    PREV = NOW;
}

void DLL_CheckStatus(DLL_INFO* dll){
    FILETIME timestamp = GetTimestamp();
    bool is_timestamp_changed = CompareFileTime(&dll->timestamp, &timestamp) != 0;
    if(is_timestamp_changed){
        UnloadDLL(dll);
        LoadDLL(dll);
    }
}

void CalculateRemainingFrameTime_MS(double* milliseconds){
    Uint64 frame_end_time_ns = SDL_GetTicksNS();
    double frame_time_spent_ns = frame_end_time_ns - PREV;
    double frame_time_spent_ms = frame_time_spent_ns / 1e6;
    *milliseconds = FRAME_TIME_MS - frame_time_spent_ms;
}

void StoreGameState(Memory::Arena* arena){
    std::ofstream file("temp_state.bin", std::ios::binary);
    file.write(reinterpret_cast<const char*>(arena->start), arena->size);
}

void RetrieveGameState(Memory::Arena* arena){
    std::ifstream file("temp_state.bin", std::ios::binary);
    file.read(reinterpret_cast<char*>(arena->start), arena->size);
}

std::filesystem::path ExecutableDirectory(){
    std::vector<wchar_t> buffer(MAX_PATH);

    for (;;) {
        DWORD length = GetModuleFileNameW(
            nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));

        if (length == 0)
            throw std::runtime_error("GetModuleFileNameW failed");

        if (length < buffer.size() - 1)
            return std::filesystem::path(buffer.data()).parent_path();

        buffer.resize(buffer.size() * 2);
    }
}

int main() {
    // Set the working directory to the .exe location.
    std::filesystem::current_path(ExecutableDirectory());
    
    void* game_memory = AllocateGameMemory();
    if(game_memory == nullptr){
        return 1;
    }
    
    SDL_Setup();    
    
    Memory::Arena* arena_main = new Memory::Arena();    
    
    Memory::Initialize(arena_main, game_memory, GAME_MEMORY_ALLOWANCE);
    
    GameData* gameData = ALLOC(arena_main, GameData);
    gameData->arena_main = arena_main;
    gameData->animation_time = ALLOC(arena_main, float);
    
    int SPRITE_COUNT = 256;
    size_t IMAGE_ARENA_SIZE = MEGABYTES(1);
    gameData->arena_images = Memory::CreateSubArena(arena_main, IMAGE_ARENA_SIZE);
    gameData->spriteBuffer = ALLOC_ARRAY(gameData->arena_images, Sprite, SPRITE_COUNT);
    gameData->tilesetBuffer = ALLOC_ARRAY(gameData->arena_images, Tileset, (int)TILESETS::COUNT);
    
    gameData->editor_data.fps_buffer_count = 500;
    gameData->editor_data.fps_buffer = ALLOC_ARRAY(arena_main, float, gameData->editor_data.fps_buffer_count);
    
    gameData->arena_scratch = Memory::CreateSubArena(arena_main, KILOBYTES(256));
    
    size_t INPUT_ARENA_SIZE = 0;
    INPUT_ARENA_SIZE += sizeof(bool) * SDL_SCANCODE_COUNT * 2;
    INPUT_ARENA_SIZE += sizeof(float) * SDL_SCANCODE_COUNT * 1;
    INPUT_ARENA_SIZE += 128;
    gameData->arena_input = Memory::CreateSubArena(arena_main, INPUT_ARENA_SIZE);
    
    gameData->input.keys_current = ALLOC_ARRAY(gameData->arena_input, bool, SDL_SCANCODE_COUNT);
    gameData->input.keys_previous = ALLOC_ARRAY(gameData->arena_input, bool, SDL_SCANCODE_COUNT);
    gameData->input.keys_held_time = ALLOC_ARRAY(gameData->arena_input, float, SDL_SCANCODE_COUNT);
    gameData->input.mouse_held_time = ALLOC_ARRAY(gameData->arena_input, float, (int)MouseButtons::COUNT);
    
    gameData->arena_levels   = Memory::CreateSubArena(arena_main, MEGABYTES(3));
    gameData->arena_entities = Memory::CreateSubArena(gameData->arena_levels, KILOBYTES(512));
    gameData->arena_commands = Memory::CreateSubArena(gameData->arena_levels, MEGABYTES(1));
    
    Gameplay* gameplay = &gameData->scenes.gameplay;
    
    gameplay->levelCount = 500;
    gameplay->levels = ALLOC_ARRAY(gameData->arena_levels, LevelData, gameplay->levelCount);
    gameplay->commandBuffer = ALLOC(arena_main, CommandBuffer);
    gameplay->commandBuffer->capacity = 20000;
    gameplay->commandBuffer->allCommands = ALLOC_ARRAY(gameData->arena_commands, AnyCommand, gameplay->commandBuffer->capacity);

    gameplay->currentAction.arena_action = CreateSubArena(arena_main, MEGABYTES(1));
    
    DLL_INFO dll;
    bool dll_successfully_loaded = LoadDLL(&dll);
    
    if(dll_successfully_loaded == false){
        return 2;
    }    
    
    dll.initialize(gameData, window, renderer);
    
    MMRESULT result = timeBeginPeriod(1);
    if(result == TIMERR_NOCANDO){
        printf("could not increase timer resolution");
        Sleep(2000);
        return 3;
    }
    
    gameData->running = true;
    float dt;
    float dt_scaler = 1;
    gameData->dt = &dt;
    gameData->dt_scaler = &dt_scaler;
    PREV = SDL_GetTicksNS();
    int dll_check_counter = 0;
    
    bool saved_once = false;
    while(gameData->running){
        
        CalculateDeltaTime(&dt,  dt_scaler);
        
        DLL_CheckStatus(&dll);        
        
        Reset(gameData->arena_scratch);
        
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            if(event.type == SDL_EVENT_QUIT){
                gameData->running = false;
                break;
            }
            
            gameData->running = dll.handleEvents(gameData, event);
            if(gameData->running == false){
                break;
            }
            
            if(event.type == SDL_EVENT_KEY_DOWN){
                
                
                if(event.key.key == SDLK_F9){
                    StoreGameState(arena_main);
                    saved_once = true;
                }
                if(event.key.key == SDLK_F10 && saved_once == true){
                    RetrieveGameState(arena_main);
                }
                
                
                // Press F for fullscreen and F again to return to original window size
                if(event.key.key == SDLK_F && !event.key.repeat){
                    bool is_fullscreen = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
                    SDL_SetWindowFullscreen(window, !is_fullscreen);
                }
            }
        }
        
        gameData->input.keys_current = SDL_GetKeyboardState(nullptr);
        
        float* delta_x = &gameData->input.mouse_x_delta;
        float* delta_y = &gameData->input.mouse_y_delta;
        *delta_x = gameData->input.mouse_x; // store last frames value
        *delta_y = gameData->input.mouse_y; // store last frames value
        gameData->input.mouse_current = SDL_GetMouseState(&gameData->input.mouse_x, &gameData->input.mouse_y);
        *delta_x = gameData->input.mouse_x - *delta_x;
        *delta_y = gameData->input.mouse_y - *delta_y;
        float dx = *delta_x;
        float dy = *delta_y;
        gameData->input.mouse_magnitude = std::sqrt(dx * dx + dy * dy);
        
        dll.update(gameData, dt);
        
        UpdateKeys(&gameData->input, dt);
        UpdateMouse(&gameData->input, dt);
        
        dll.draw(gameData, renderer);
        
        double time_to_sleep_ms;
        CalculateRemainingFrameTime_MS(&time_to_sleep_ms);
        
        if(time_to_sleep_ms > 0){
            if(time_to_sleep_ms > 1){
                SDL_Delay(time_to_sleep_ms - 1);
            }
            while (time_to_sleep_ms > 0) {
                CalculateRemainingFrameTime_MS(&time_to_sleep_ms);        
            }
        }
        else{
            //printf("missed frame \n");
        }
    }
    
    dll.quit(renderer);
    SDL_Quit();
    return 0;
}
