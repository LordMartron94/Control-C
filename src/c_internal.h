#pragma once

#include "../control.h"

struct CRepl {
  CReplConfiguration configuration;
  CColorMode           color_mode;
  boolean              should_exit;

  CCommand *commands;
  uint32    command_count;
  uint32    command_capacity;
};

#define CONTROL_REPL_INPUT_MAX 512
#define CONTROL_REPL_COMMAND_INITIAL_CAPACITY 8
