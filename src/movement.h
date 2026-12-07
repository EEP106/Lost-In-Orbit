#pragma once

#include "entity.h"
#include "levels.h"

void SFX_Walksound_check(Entity *mover, LevelData *level, int test_x, int test_y);
bool TryMove(Entity* mover, LevelData* level, CommandBuffer* commandBuffer, int xDir, int yDir, int strength);
