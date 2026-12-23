#pragma once
#include "arena.h"
#include "command.h"
#include <cassert>

const int ACTION_BUFFER_CAPACITY = 1024;

struct ActionBuffer{
  int steps = 0;
  int lastStep = 0;
  int index = 0;
  bool isSorted = false;
  int* commandSteps;
  AnyCommand* commands;
  bool* slidingDuringStep;

  ActionBuffer(Memory::Arena* arena_scratch){
    commands = ALLOC_ARRAY(arena_scratch, AnyCommand, ACTION_BUFFER_CAPACITY);
    commandSteps = ALLOC_ARRAY(arena_scratch, int, ACTION_BUFFER_CAPACITY);
    slidingDuringStep = ALLOC_ARRAY(arena_scratch, bool, ACTION_BUFFER_CAPACITY);
  };

  void Append(AnyCommand command, int stepOffset = 0){
    if (stepOffset != 0) isSorted = false;
    assert(command.command.type != CMD_TYPE::NONE);
    assert(index < ACTION_BUFFER_CAPACITY);
    commands[index] = command;
    commandSteps[index] = steps + stepOffset;
    lastStep = commandSteps[index] > lastStep ? commandSteps[index] : lastStep; 
    index++;
      }

  void Sort(){
    // Insertion sort over the first `index` entries so commands are
    // ordered by step (commandSteps is non-decreasing), which groups
    // each step's commands contiguously. Stable: equal steps keep
    // their original relative order.
    for(int i = 1; i < index; i++){
      AnyCommand command = commands[i];
      int step = commandSteps[i];
      int j = i - 1;
      while(j >= 0 && commandSteps[j] > step){
        commands[j + 1] = commands[j];
        commandSteps[j + 1] = commandSteps[j];
        j--;
      }
      commands[j + 1] = command;
      commandSteps[j + 1] = step;
    }
    isSorted = true;
  }

  AnyCommand* GetStep(int step, int& stepLength){
    if (!isSorted){
      Sort();
    }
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
