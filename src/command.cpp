#include "command.h"
#include "entity.h"
#include "levels.h"
#include <cassert>

enum class FromRedo {No, Yes};
void Revert(AnyCommand cmd, LevelData* level, CommandBuffer* commandBuffer);
void Execute(AnyCommand cmd, LevelData* level, CommandBuffer* commandBuffer, FromRedo fromRedo = FromRedo::No){
  switch(cmd.command.type){
  case CMD_TYPE::NONE:
    break;
  case CMD_TYPE::MOVE: {
      MoveCommand mv = cmd.move;
      Entity* entity = GetEntity(level, mv.xPos, mv.yPos);
      assert(entity != nullptr);
      entity->x = entity->x_next;
      entity->y = entity->y_next;
      entity->x_next += mv.xDir;
      entity->y_next += mv.yDir;
      if(fromRedo == FromRedo::Yes){
        entity->progress_01 = 0;
        entity->action = Actions::NONE;
        entity->x = entity->x_next;
        entity->y = entity->y_next;
      }
      else{
        entity->action = Actions::MOVING;
      }
      if(fromRedo == FromRedo::No){
        PostMove(entity, level,commandBuffer);
      }
      break;
    }
  case CMD_TYPE::ROTATE:{
      RotateCommand* rotate = &cmd.rotate;
      Entity* entity = GetEntity(level, rotate->xPos, rotate->yPos);
      assert(entity != nullptr);
      if(!HasBehaviour(entity, CAN_ROTATE)){
        break;
      }
      if(fromRedo == FromRedo::No){
        PreRotation(entity, level, commandBuffer, rotate->from, rotate->to);
      }
      entity->facing_previous = rotate->from;
      entity->facing_current = rotate->to;
      if(fromRedo == FromRedo::No){
        PostRotation(entity, level, commandBuffer, rotate->from, rotate->to);
      }
      break;
    }
  case CMD_TYPE::MODIFY_BEHAVIOUR:{
      ModifyBehaviourCommand modify = cmd.modify;
      Entity* entity = GetEntity(level, modify.xPos, modify.yPos);
      assert(entity != nullptr);
      if(modify.mode == ModifyBehaviourCommand::ADD){
        AddBehaviour(entity, modify.flag); 
      }
      else{
        RemoveBehaviour(entity, modify.flag); 
      }
      break;
    }
    case CMD_TYPE::ADD:{
      AddCommand* add = &cmd.add;
      AddEntity(add->id, add->xPos, add->yPos, level);
      break;
    }
    case CMD_TYPE::REMOVE:{
      RemoveCommand* remove = &cmd.remove;
      Entity* entity = &level->entityBuffer[remove->entityIndex];
      assert(entity != nullptr);
      assert(entity->x == remove->xPos && entity->y == remove->yPos);
      *entity = {};
      break;          
      }
    case CMD_TYPE::SET_ACTION:{
      SetActionCommand* set = &cmd.set_action;
      Entity* entity = GetEntity(level, set->xPos, set->yPos);
      assert(entity != nullptr);
      entity->action = set->to;
      break;
      }
    case CMD_TYPE::TILE_CHANGE: {
      TileChangeCommand* tile = &cmd.tile_change;

      level->cells[tile->y * level->w + tile->x] = tile->tileNew;
      break;
      }
    case CMD_TYPE::SWAP_ENTITIES:{
      SwapEntitiesCommand swap = cmd.swap_entities;
      Entity* a = GetEntity(level, swap.ax, swap.ay);
      Entity* b = GetEntity(level, swap.bx, swap.by);
      assert(a != nullptr && b != nullptr);
      a->x_next = swap.bx;
      a->y_next = swap.by;
      b->x_next = swap.ax;
      b->y_next = swap.ay;
      if(fromRedo == FromRedo::Yes){
        a->progress_01 = 0;
        b->progress_01 = 0;
        a->action = Actions::NONE;
        b->action = Actions::NONE;

        a->x = a->x_next;
        a->y = a->y_next;
        b->x = b->x_next;
        b->y = b->y_next;
      }
      else{
        a->action = Actions::MOVING;
        b->action = Actions::MOVING;
      }
      break;
      }
      case CMD_TYPE::RESET_LEVEL:{
      ResetLevelCommand reset = cmd.reset_level;
      for (int i = reset.stepCount - 1; i >= 0; i--) {
        Revert(commandBuffer->allCommands[i], level, commandBuffer);
      }
      break;
    }
    }
}

void Revert(AnyCommand cmd, LevelData* level, CommandBuffer* commandBuffer){    
  switch(cmd.command.type){
    case CMD_TYPE::NONE:
      break;
    case CMD_TYPE::MOVE:{
      MoveCommand mv = cmd.move;
      Entity* entity = GetEntity(level, mv.xPos + mv.xDir, mv.yPos + mv.yDir);
      assert(entity != nullptr);
      entity->x = mv.xPos;      
      entity->y = mv.yPos;
      entity->x_next = entity->x;
      entity->y_next = entity->y;
      entity->progress_01 = 0;
      }
       break;
    case CMD_TYPE::ROTATE:{
      RotateCommand rotate = cmd.rotate;
      Entity* entity = GetEntity(level, rotate.xPos, rotate.yPos);
      assert(entity != nullptr);
      if(!HasBehaviour(entity, CAN_ROTATE)){
        break;
      }
      entity->facing_current = rotate.from;
      entity->progress_01 = 0;
      break;
      }
    case CMD_TYPE::MODIFY_BEHAVIOUR: {
      ModifyBehaviourCommand modify = cmd.modify;
      Entity* entity = GetEntity(level, modify.xPos, modify.yPos);
      assert(entity != nullptr);
      if(modify.mode == ModifyBehaviourCommand::ADD){
        RemoveBehaviour(entity, modify.flag); 
      }
      else{
        AddBehaviour(entity, modify.flag); 
      }
      break;
    }
    case CMD_TYPE::ADD:{
        AddCommand* add = &cmd.add;
        RemoveEntity(add->xPos, add->yPos, level);
        break;          
      }
    case CMD_TYPE::REMOVE:{
        RemoveCommand* remove = &cmd.remove;

        Entity* entity = &level->entityBuffer[remove->entityIndex];
        assert(!entity->active);
        *entity = {};
        entity->active = true;
        entity->x = remove->xPos;
        entity->y = remove->yPos;
        entity->x_next = remove->xPos;
        entity->y_next = remove->yPos;
        entity->id = remove->storedID;
        entity->behaviour = remove->storedBehaviour;
        
        break;            
      }
    case CMD_TYPE::SET_ACTION:{
      SetActionCommand* set = &cmd.set_action;
      Entity* entity = GetEntity(level, set->xPos, set->yPos);
      assert(entity != nullptr);
      entity->action = set->from;
      break;
      }
    case CMD_TYPE::TILE_CHANGE: {
      TileChangeCommand* tile = &cmd.tile_change;

      level->cells[tile->y * level->w + tile->x] = tile->tileOld;

      break;
    }
    case CMD_TYPE::SWAP_ENTITIES:{
      SwapEntitiesCommand swap = cmd.swap_entities;
      Entity* a = GetEntity(level, swap.bx, swap.by);
      Entity* b = GetEntity(level, swap.ax, swap.ay);
      assert(a != nullptr && b != nullptr);
      a->x = swap.ax;
      a->y = swap.ay;
      b->x = swap.bx;
      b->y = swap.by;
      a->x_next = swap.ax;
      a->y_next = swap.ay;
      b->x_next = swap.bx;
      b->y_next = swap.by;
      a->progress_01 = 0;
      b->progress_01 = 0;
      a->action = Actions::NONE;
      b->action = Actions::NONE;
      break;
    }
    case CMD_TYPE::RESET_LEVEL:{
      ResetLevelCommand reset = cmd.reset_level;
      for (int i = 0; i < reset.stepCount; i++) {
        Execute(commandBuffer->allCommands[i], level, commandBuffer, FromRedo::Yes);
      }
      break;
    }
  }
}

void Queue(CommandBuffer *buffer, AnyCommand cmd){
  assert(cmd.command.type != CMD_TYPE::NONE);

  if (buffer->head > buffer->index){
    buffer->head = buffer->index;
    buffer->queueHead = buffer->index;
  }
  assert(buffer->queueHead < buffer->capacity);

  buffer->allCommands[buffer->queueHead] = cmd;
  buffer->allCommands[buffer->queueHead].command.timestamp = buffer->timestamp;
  buffer->queueHead++;
}

void Push(CommandBuffer* buffer, AnyCommand cmd, LevelData* level){
  assert(buffer->queueHead == buffer->index); // Trying to push to non flushed queue!
  
  Queue(buffer, cmd);
  Flush(buffer, level);
}

void Flush(CommandBuffer* buffer, LevelData* level){
  assert(buffer->index < buffer->queueHead); // Nothing to flush
  while(buffer->index < buffer->queueHead){
    AnyCommand command = buffer->allCommands[buffer->index];
    Execute(command, level, buffer);
    buffer->index++;
  }
  buffer->head = buffer->index;
}

void CancleQueue(CommandBuffer* buffer, LevelData* level){
  assert(buffer->queueHead > buffer->head); // No queue to cancel
  buffer->queueHead = buffer->head;
  buffer->index = buffer->head;
}

void Undo(CommandBuffer* cmdBuffer, LevelData* level){
  if(cmdBuffer->index == 0){
    return;
  }
  cmdBuffer->index--;
  cmdBuffer->queueHead = cmdBuffer->index;

  AnyCommand cmd = cmdBuffer->allCommands[cmdBuffer->index];
  assert(cmd.command.type != CMD_TYPE::NONE);
  uint32_t timestamp = cmd.command.timestamp;
  Revert(cmd, level, cmdBuffer);

  if(cmdBuffer->index > 0){
    if(cmdBuffer->allCommands[cmdBuffer->index - 1].command.timestamp == timestamp){
      Undo(cmdBuffer, level);
    } 
  }
}

void UndoTo(CommandBuffer* cmdBuffer, LevelData* level, int index){
  assert(cmdBuffer->index > index);
  assert(index >= 0);

  while (cmdBuffer->index > index){
    cmdBuffer->index--;
    AnyCommand command = cmdBuffer->allCommands[cmdBuffer->index];
    Revert(command, level, cmdBuffer);
  }
  cmdBuffer->queueHead = cmdBuffer->index;
  cmdBuffer->head = cmdBuffer->index;
}

void Redo(CommandBuffer* cmdBuffer, LevelData* level){
  AnyCommand cmd = cmdBuffer->allCommands[cmdBuffer->index];
    if(cmdBuffer->index == cmdBuffer->head){
    return;
  }
  assert(cmd.command.type != CMD_TYPE::NONE);
  uint32_t timestamp = cmd.command.timestamp;
  Execute(cmd, level, cmdBuffer, FromRedo::Yes);

  cmdBuffer->index++;
  cmdBuffer->queueHead = cmdBuffer->index;

  if(cmdBuffer->index != cmdBuffer->head){
    AnyCommand nextCommand = cmdBuffer->allCommands[cmdBuffer->index];
    if(nextCommand.command.timestamp == timestamp){
      Redo(cmdBuffer, level);
    }
  }
}
void ResetCommandBuffer(CommandBuffer* buffer){
  buffer->index = 0;
  buffer->queueHead = 0;
  buffer->head = 0;
  buffer->timestamp = 0;
}
