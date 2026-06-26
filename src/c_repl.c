#include "../control.h"
#include "./c_internal.h"

#include <signal.h>
#include <stdlib.h>

static volatile sig_atomic_t s_control_repl_interrupt_requested = 0;

static void control_repl_stored_command_aliases_free(CReplStoredCommand *stored_command) {
  uint8 alias_index;

  if (stored_command == NULL || stored_command->alias_storage == NULL) {
    return;
  }

  for (alias_index = 0; alias_index < stored_command->alias_storage_count; alias_index++) {
    if (stored_command->alias_storage[alias_index] != NULL) {
      free(stored_command->alias_storage[alias_index]);
      stored_command->alias_storage[alias_index] = NULL;
    }
  }

  free(stored_command->alias_storage);
  stored_command->alias_storage       = NULL;
  stored_command->alias_storage_count = 0;
  stored_command->command.aliases     = NULL;
  stored_command->command.alias_count = 0;
}

static boolean control_repl_stored_command_aliases_store(CReplStoredCommand *stored_command, const CCommand *source_command) {
  uint8 alias_index;

  if (stored_command == NULL || source_command == NULL) {
    return FALSE;
  }

  stored_command->command             = *source_command;
  stored_command->alias_storage       = NULL;
  stored_command->alias_storage_count = 0;
  stored_command->command.aliases     = NULL;
  stored_command->command.alias_count  = 0;

  if (source_command->aliases == NULL || source_command->alias_count == 0) {
    return TRUE;
  }

  stored_command->alias_storage = (char **)calloc((size_t)source_command->alias_count, sizeof(char *));
  if (stored_command->alias_storage == NULL) {
    return FALSE;
  }

  for (alias_index = 0; alias_index < source_command->alias_count; alias_index++) {
    const char *alias_text;
    uint_large  alias_length;
    char       *alias_copy;

    alias_text = source_command->aliases[alias_index];
    if (alias_text == NULL) {
      continue;
    }

    alias_length = nexus_strings_string_length(alias_text) + 1;
    alias_copy   = (char *)malloc(alias_length);
    if (alias_copy == NULL) {
      control_repl_stored_command_aliases_free(stored_command);
      return FALSE;
    }

    nexus_strings_string_copy(alias_copy, alias_length, alias_text);
    stored_command->alias_storage[alias_index] = alias_copy;
  }

  stored_command->alias_storage_count = source_command->alias_count;
  stored_command->command.aliases     = stored_command->alias_storage;
  stored_command->command.alias_count = source_command->alias_count;
  return TRUE;
}

static void control_repl_on_sigint(int signal_number) {
  if (s_control_repl_interrupt_requested != 0) {
    (void)signal(SIGINT, SIG_DFL);
    (void)raise(SIGINT);
    return;
  }

  (void)signal_number;
  s_control_repl_interrupt_requested = 1;
}

static void control_repl_print_prompt(CRepl *repl) {
  char open_sequence[32];
  char close_sequence[16];

  control_color_style_format_open(open_sequence, (uint_large)NEXUS_SIZEOF(open_sequence), repl->color_mode, &repl->configuration.palette.prompt);
  control_color_style_format_close(close_sequence, (uint_large)NEXUS_SIZEOF(close_sequence), repl->color_mode);

  (void)nexus_stdio_stdout_write_formatted("%s%s%s ", open_sequence, repl->configuration.prompt != NULL ? repl->configuration.prompt : ">", close_sequence);
  (void)nexus_stdio_stdout_flush();
}

static void control_repl_print_error(CRepl *repl, const char *message) {
  char open_sequence[32];
  char close_sequence[16];

  control_color_style_format_open(open_sequence, (uint_large)NEXUS_SIZEOF(open_sequence), repl->color_mode, &repl->configuration.palette.error);
  control_color_style_format_close(close_sequence, (uint_large)NEXUS_SIZEOF(close_sequence), repl->color_mode);

  (void)nexus_stdio_stdout_write_formatted("%s%s%s\n", open_sequence, message, close_sequence);
}

static uint_large control_repl_first_space_index(const char *text) {
  uint_large index;

  if (text == NULL) {
    return 0;
  }

  for (index = 0; text[index] != '\0'; index++) {
    if (text[index] == ' ' || text[index] == '\t') {
      return index;
    }
  }

  return index;
}

static void control_repl_trim_newline(char *line) {
  uint_large line_length;
  uint_large index;

  if (line == NULL) {
    return;
  }

  line_length = nexus_strings_string_length(line);
  for (index = line_length; index > 0; index--) {
    if (line[index - 1] == '\n' || line[index - 1] == '\r') {
      line[index - 1] = '\0';
    } else {
      break;
    }
  }
}

static boolean control_repl_string_equals_command(const char *left, const char *right) {
  if (left == NULL || right == NULL) {
    return FALSE;
  }

  return nexus_strings_string_equals(left, right) == TRUE;
}

static boolean control_repl_command_matches(const CCommand *command, const char *token) {
  uint8 alias_index;

  if (command == NULL || token == NULL) {
    return FALSE;
  }

  if (control_repl_string_equals_command(command->name, token) == TRUE) {
    return TRUE;
  }

  if (command->aliases == NULL) {
    return FALSE;
  }

  for (alias_index = 0; alias_index < command->alias_count; alias_index++) {
    if (control_repl_string_equals_command(command->aliases[alias_index], token) == TRUE) {
      return TRUE;
    }
  }

  return FALSE;
}

static void control_repl_builtin_help_execute(void *user_data, const char *input_line) {
  CRepl  *repl;
  uint32  index;
  char    open_sequence[32];
  char    close_sequence[16];
  char    emphasis_open[32];
  char    emphasis_close[16];

  (void)input_line;

  repl = (CRepl *)user_data;
  if (repl == NULL) {
    return;
  }

  control_color_style_format_open(open_sequence, (uint_large)NEXUS_SIZEOF(open_sequence), repl->color_mode, &repl->configuration.palette.command);
  control_color_style_format_close(close_sequence, (uint_large)NEXUS_SIZEOF(close_sequence), repl->color_mode);
  control_color_style_format_open(emphasis_open, (uint_large)NEXUS_SIZEOF(emphasis_open), repl->color_mode, &repl->configuration.palette.emphasis);
  control_color_style_format_close(emphasis_close, (uint_large)NEXUS_SIZEOF(emphasis_close), repl->color_mode);

  (void)nexus_stdio_stdout_write_formatted("%sAvailable commands:%s\n", open_sequence, close_sequence);
  for (index = 0; index < repl->command_count; index++) {
    (void)nexus_stdio_stdout_write_formatted("  %s%s%s - %s\n", emphasis_open, repl->commands[index].command.name, emphasis_close,
                                             repl->commands[index].command.description != NULL ? repl->commands[index].command.description : "");
  }
}

static void control_repl_builtin_quit_execute(void *user_data, const char *input_line) {
  CRepl *repl;

  (void)input_line;

  repl = (CRepl *)user_data;
  if (repl != NULL) {
    repl->should_exit = TRUE;
  }
}

static void control_repl_register_builtin_commands(CRepl *repl) {
  CCommand help_command;
  CCommand quit_command;
  char    *help_aliases[1];
  char    *quit_aliases[1];

  if (repl->configuration.enable_built_in_help_command == TRUE) {
    help_aliases[0]          = "?";
    help_command.name        = "help";
    help_command.description = "Show available commands.";
    help_command.aliases     = help_aliases;
    help_command.alias_count = 1;
    help_command.user_data   = repl;
    help_command.execute     = control_repl_builtin_help_execute;
    control_repl_command_register(repl, help_command);
  }

  if (repl->configuration.enable_built_in_quit_command == TRUE) {
    quit_aliases[0]          = "exit";
    quit_command.name        = "quit";
    quit_command.description = "Exit the REPL.";
    quit_command.aliases     = quit_aliases;
    quit_command.alias_count = 1;
    quit_command.user_data   = repl;
    quit_command.execute     = control_repl_builtin_quit_execute;
    control_repl_command_register(repl, quit_command);
  }
}

CRepl *control_repl_create(CReplConfiguration configuration) {
  CRepl *repl;

  repl = (CRepl *)malloc(NEXUS_SIZEOF(*repl));
  if (repl == NULL) {
    return NULL;
  }

  repl->configuration = configuration;
  if (repl->configuration.prompt == NULL) {
    repl->configuration.prompt = ">";
  }

  repl->color_mode      = control_color_mode_detect();
  repl->should_exit     = FALSE;
  repl->commands        = NULL;
  repl->command_count   = 0;
  repl->command_capacity = 0;

  control_color_diagnostics_log(repl->color_mode, &repl->configuration.palette);
  control_repl_register_builtin_commands(repl);

  /*
  Diagnostics and any prior output may leave the terminal in an unexpected SGR state.
  Reset before the REPL prints its first prompt or before callers write welcome text.
  */
  (void)nexus_stdio_stdout_write_cstring("\033[0m");
  (void)nexus_stdio_stdout_flush();

  return repl;
}

void control_repl_destroy(CRepl *repl) {
  uint32 command_index;

  if (repl == NULL) {
    return;
  }

  if (repl->commands != NULL) {
    for (command_index = 0; command_index < repl->command_count; command_index++) {
      control_repl_stored_command_aliases_free(&repl->commands[command_index]);
    }

    free(repl->commands);
    repl->commands = NULL;
  }

  repl->command_count    = 0;
  repl->command_capacity = 0;
  free(repl);
}

void control_repl_command_register(CRepl *repl, CCommand command) {
  CReplStoredCommand *stored_command;

  if (repl == NULL || command.name == NULL || command.execute == NULL) {
    return;
  }

  if (repl->commands == NULL) {
    repl->command_capacity = CONTROL_REPL_COMMAND_INITIAL_CAPACITY;
    repl->commands         = (CReplStoredCommand *)calloc((size_t)repl->command_capacity, NEXUS_SIZEOF(CReplStoredCommand));
    if (repl->commands == NULL) {
      return;
    }
  } else if (repl->command_count >= repl->command_capacity) {
    CReplStoredCommand *resized_commands;
    uint32              new_capacity;

    new_capacity      = repl->command_capacity + CONTROL_REPL_COMMAND_INITIAL_CAPACITY;
    resized_commands  = (CReplStoredCommand *)realloc(repl->commands, (size_t)new_capacity * NEXUS_SIZEOF(CReplStoredCommand));
    if (resized_commands == NULL) {
      return;
    }

    repl->commands         = resized_commands;
    repl->command_capacity = new_capacity;
  }

  stored_command = &repl->commands[repl->command_count];
  if (control_repl_stored_command_aliases_store(stored_command, &command) == FALSE) {
    return;
  }

  repl->command_count++;
}

void control_repl_run(CRepl *repl) {
  char    input_line[CONTROL_REPL_INPUT_MAX];
  char    command_token[CONTROL_REPL_INPUT_MAX];
  uint32  index;
  boolean reached_eof;
#if defined(NEXUS_PLATFORM_POSIX)
  struct sigaction sigint_action;
  struct sigaction previous_sigint_action;
#else
  void (*previous_sigint_handler)(int);
#endif

  if (repl == NULL) {
    return;
  }

  repl->should_exit = FALSE;
  s_control_repl_interrupt_requested = 0;

#if defined(NEXUS_PLATFORM_POSIX)
  sigint_action.sa_handler = control_repl_on_sigint;
  (void)sigemptyset(&sigint_action.sa_mask);
  sigint_action.sa_flags = 0;
  (void)sigaction(SIGINT, &sigint_action, &previous_sigint_action);
#else
  previous_sigint_handler = signal(SIGINT, control_repl_on_sigint);
#endif

  if (nexus_stdio_stdin_is_terminal() == FALSE) {
    (void)nexus_stdio_stdout_write_cstring("control: stdin is not a terminal; REPL input may not work interactively.\n");
    (void)nexus_stdio_stdout_flush();
  }

  while (repl->should_exit == FALSE) {
    if (s_control_repl_interrupt_requested != 0) {
      repl->should_exit = TRUE;
      break;
    }

    control_repl_print_prompt(repl);

    if (nexus_stdio_stdin_read_line(input_line, (uint_large)NEXUS_SIZEOF(input_line), &reached_eof) != NEXUS_ERROR_NONE || reached_eof == TRUE) {
      break;
    }

    if (s_control_repl_interrupt_requested != 0) {
      repl->should_exit = TRUE;
      break;
    }

    control_repl_trim_newline(input_line);
    if (input_line[0] == '\0') {
      continue;
    }

    {
      NexusStringFormatResult copy_result;

      copy_result = nexus_strings_string_copy_with_truncation(command_token, (uint_large)NEXUS_SIZEOF(command_token), input_line);
      if (copy_result.truncated == TRUE) {
        control_repl_print_error(repl, "Input is too long.");
        continue;
      }
    }

    command_token[control_repl_first_space_index(command_token)] = '\0';

    for (index = 0; index < repl->command_count; index++) {
      if (control_repl_command_matches(&repl->commands[index].command, command_token) == TRUE) {
        repl->commands[index].command.execute(repl->commands[index].command.user_data, input_line);
        break;
      }
    }

    if (index == repl->command_count) {
      control_repl_print_error(repl, "Unknown command.");
    }
  }

#if defined(NEXUS_PLATFORM_POSIX)
  (void)sigaction(SIGINT, &previous_sigint_action, NULL);
#else
  (void)signal(SIGINT, previous_sigint_handler);
#endif
  (void)nexus_stdio_stdout_write_cstring("\n");
}
