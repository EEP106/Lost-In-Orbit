#pragma once
struct SDL_Renderer;

bool VideoStart(const char* path);
void VideoUpdate(float dt);
void VideoDraw(SDL_Renderer* renderer);
bool VideoIsPlaying();
void VideoStop();