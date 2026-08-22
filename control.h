#pragma once

#include <nexus.h>

/* ---------------------------------------------------------------------------- */
/* COLOR                                                                        */
/* ---------------------------------------------------------------------------- */

/*
CColorMode identifies which color representation Control uses when rendering REPL output.

Control resolves the active mode once during REPL creation from Nexus terminal detection.
*/
typedef enum CColorMode {
  /*
  CCM_NONE disables escape sequences and renders plain text.
  */
  CCM_NONE = 0,

  /*
  CCM_ANSI uses the ansi_foreground field from each CColorStyle.
  */
  CCM_ANSI,

  /*
  CCM_TRUECOLOR uses the truecolor_foreground field from each CColorStyle.
  */
  CCM_TRUECOLOR
} CColorMode;

/*
CColorStyle stores both ANSI and truecolor representations for a single rendered element.

Each palette entry provides foreground values and may optionally provide a background.
A zero ANSI background or transparent truecolor background leaves the background unchanged.
Control selects the active representation from the detected CColorMode.
*/
typedef struct CColorStyle {
  uint8           ansi_foreground;
  NexusColorRGBA8 truecolor_foreground;
  uint8           ansi_background;
  NexusColorRGBA8 truecolor_background;
} CColorStyle;

/*
CReplPalette stores user-configurable colors for REPL rendering elements.
*/
typedef struct CReplPalette {
  CColorStyle prompt;
  CColorStyle input;
  CColorStyle command;
  CColorStyle error;
  CColorStyle emphasis;
  CColorStyle comment;
} CReplPalette;

/*
control_color_mode_detect resolves the active color mode for stdout using Nexus terminal detection.
*/
extern CColorMode control_color_mode_detect(void);

/*
control_palette_default initializes palette with Control's built-in defaults.

palette must not be NULL.
*/
extern void control_palette_default(CReplPalette *palette);

/*
control_color_style_format_open writes the opening escape sequence for style into buffer.

When color_mode is CCM_NONE, buffer is set to an empty string.
*/
extern void control_color_style_format_open(char *buffer, uint_large buffer_max_length, CColorMode color_mode, const CColorStyle *style);

/*
control_color_style_format_close writes the reset escape sequence for style into buffer.

When color_mode is CCM_NONE, buffer is set to an empty string.
*/
extern void control_color_style_format_close(char *buffer, uint_large buffer_max_length, CColorMode color_mode);

/*
control_color_diagnostics_log writes the resolved color configuration and terminal detection inputs to stderr.

Diagnostics are plain text and never use color escape sequences.
*/
extern void control_color_diagnostics_log(CColorMode color_mode, const CReplPalette *palette);

/* ---------------------------------------------------------------------------- */
/* REPL                                                                         */
/* ---------------------------------------------------------------------------- */

/*
CCommandExecuteFunc is invoked when a registered REPL command matches user input.

input_line contains the full trimmed input line, including arguments after the command name.
*/
typedef void CCommandExecuteFunc(void *user_data, const char *input_line);

/*
CCommand describes a user-registered REPL command.

name, description, and aliases may point at caller-owned memory only until
control_repl_command_register returns. Registration copies alias strings into
REPL-owned storage.
*/
typedef struct CCommand {
  const char *name;
  const char *description;

  char **aliases;
  uint8  alias_count;

  void                *user_data;
  CCommandExecuteFunc *execute;
} CCommand;

/*
CRepl is an opaque interactive command loop handle.
*/
typedef struct CRepl CRepl;

/*
CReplConfiguration configures REPL behavior and default rendering.
*/
typedef struct CReplConfiguration {
  const char  *prompt;
  CReplPalette palette;
  boolean      enable_built_in_help_command;
  boolean      enable_built_in_quit_command;
} CReplConfiguration;

/*
control_repl_create creates a REPL from configuration.

The returned REPL detects color mode during creation and registers built-in help and quit commands
when enabled in configuration. Returns NULL when allocation fails.
*/
extern CRepl *control_repl_create(CReplConfiguration configuration);

/*
control_repl_destroy releases a REPL created by control_repl_create.
*/
extern void control_repl_destroy(CRepl *repl);

/*
control_repl_command_register adds a command to a REPL.

Commands are matched by name or alias against the first whitespace-delimited token of user input.
Alias strings are copied into REPL-owned storage and remain valid for the lifetime of repl.
*/
extern void control_repl_command_register(CRepl *repl, CCommand command);

/*
control_repl_run starts the interactive read/eval loop.

The loop reads lines from stdin until the user invokes quit/exit, EOF is reached, SIGINT is received,
or should_exit is set.
*/
extern void control_repl_run(CRepl *repl);
