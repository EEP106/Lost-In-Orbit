#pragma once
#include "arena.h"
#include "command.h"
#include <cassert>

const int ACTION_BUFFER_CAPACITY = 1024;

struct ActionBuffer{
  int steps = 0;
  int index = 0;
  int* commandSteps;
  AnyCommand* commands;

  ActionBuffer(Memory::Arena* arena_scratch){
    commands = ALLOC_ARRAY(arena_scratch, AnyCommand, ACTION_BUFFER_CAPACITY);
    commandSteps = ALLOC_ARRAY(arena_scratch, int, ACTION_BUFFER_CAPACITY);
  };

  void Append(AnyCommand command){
    assert(command.command.type != CMD_TYPE::NONE);
    assert(index < ACTION_BUFFER_CAPACITY);
    commands[index] = command;
    commandSteps[index] = steps;
    index++;
  }

  AnyCommand* GetStep(int step, int& stepLength){
    AnyCommand* firstCommandOfStep = nullptr;
    stepLength = 0;

    for(int i = 0; i < index; i++){
      if (commandSteps[i] == step){
        firstCommandOfStep = &commands[i];
        break;
      };
    }

    for(int i = 0; i < index; i++)
    {
      if (commandSteps[i] == step){
        stepLength++;
      }
      else if(stepLength > 0) break;
    }

    return firstCommandOfStep;
  }
};

ActionBuffer TakeInput(Memory::Arena* arena_scratch, LevelData* level, CommandBuffer* commandBuffer, Entity* playerEntity, int xDir, int yDir);
