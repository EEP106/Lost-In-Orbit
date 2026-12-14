#pragma once

#include "arena.h"
#include "entity.h"
#include "levels.h"

void GetConnectedSlimesTo(Entity* entity, LevelData* level, Memory::Arena* arena_scratch, Entity*** slimesConnected, int& connectedCount);
void MoveSlime(Memory::Arena* arena_scratch, LevelData* level, CommandBuffer* command, int xDir, int yDir, Entity* source = nullptr);
void MoveSlime(Memory::Arena* arena_scratch, LevelData* level, CommandBuffer* command, int xDir, int yDir, Entity** slimeBuffer, int slimeCount, Entity* source = nullptr);
bool TryShuffle(LevelData* level, CommandBuffer* command, int xDir, int yDir);
Entity** GetUnsupportedEntities(int& unsupportedCount, Memory::Arena* arena_scratch, LevelData* level);
