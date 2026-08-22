#include "../control.h"

static CColorMode control_color_mode_from_nexus(NexusColorOutputCapability capability) {
  switch (capability) {
  case NCOC_ANSI:
    return CCM_ANSI;
  case NCOC_TRUECOLOR:
    return CCM_TRUECOLOR;
  default:
    return CCM_NONE;
  }
}

CColorMode control_color_mode_detect(void) {
  NexusTerminalOutputCapabilities capabilities;
  NexusColorOutputCapability      color_capability;

  if (nexus_terminal_stdout_capabilities_get(&capabilities) != NEXUS_ERROR_NONE) {
    return CCM_NONE;
  }

  color_capability = nexus_terminal_color_output_capability_get(&capabilities);
  return control_color_mode_from_nexus(color_capability);
}

static void control_color_ansi_format(char *buffer, uint_large buffer_max_length, uint8 ansi_foreground, uint8 ansi_background) {
  if (buffer == NULL || buffer_max_length == 0) {
    return;
  }

  buffer[0] = '\0';

  if (ansi_foreground == 0 && ansi_background == 0) {
    return;
  }

  /*
  Bright ANSI foreground codes (90-97) are emitted as bold + base color (1;30-37).
  Many terminal emulators (including embedded VTE hosts) do not implement 90-97 reliably.
  */
  if (ansi_foreground >= 90 && ansi_foreground <= 97) {
    if (ansi_background != 0) {
      (void)nexus_strings_string_format(buffer, buffer_max_length, "\033[1;%u;%um", (unsigned)(ansi_foreground - 60U), (unsigned)ansi_background);
    } else {
      (void)nexus_strings_string_format(buffer, buffer_max_length, "\033[1;%um", (unsigned)(ansi_foreground - 60U));
    }
    return;
  }

  if (ansi_foreground != 0 && ansi_background != 0) {
    (void)nexus_strings_string_format(buffer, buffer_max_length, "\033[%u;%um", (unsigned)ansi_foreground, (unsigned)ansi_background);
  } else if (ansi_foreground != 0) {
    (void)nexus_strings_string_format(buffer, buffer_max_length, "\033[%um", (unsigned)ansi_foreground);
  } else {
    (void)nexus_strings_string_format(buffer, buffer_max_length, "\033[%um", (unsigned)ansi_background);
  }
}

void control_color_style_format_open(char *buffer, uint_large buffer_max_length, CColorMode color_mode, const CColorStyle *style) {
  if (buffer == NULL || buffer_max_length == 0 || style == NULL) {
    return;
  }

  buffer[0] = '\0';

  if (color_mode == CCM_NONE) {
    return;
  }

  if (color_mode == CCM_ANSI) {
    control_color_ansi_format(buffer, buffer_max_length, style->ansi_foreground, style->ansi_background);
    return;
  }

  {
    NexusStringFormatResult format_result;

    if (style->truecolor_foreground.alpha != 0 && style->truecolor_background.alpha != 0) {
      format_result = nexus_strings_string_format_with_truncation(buffer, buffer_max_length, "\x1b[38;2;%d;%d;%d;48;2;%d;%d;%dm",
                                                                  (int)style->truecolor_foreground.red, (int)style->truecolor_foreground.green,
                                                                  (int)style->truecolor_foreground.blue, (int)style->truecolor_background.red,
                                                                  (int)style->truecolor_background.green, (int)style->truecolor_background.blue);
    } else if (style->truecolor_foreground.alpha != 0) {
      format_result =
          nexus_strings_string_format_with_truncation(buffer, buffer_max_length, "\x1b[38;2;%d;%d;%dm", (int)style->truecolor_foreground.red,
                                                      (int)style->truecolor_foreground.green, (int)style->truecolor_foreground.blue);
    } else if (style->truecolor_background.alpha != 0) {
      format_result = nexus_strings_string_format_with_truncation(buffer, buffer_max_length, "\x1b[48;2;%d;%d;%dm",
                                                                  (int)style->truecolor_background.red,
                                                                  (int)style->truecolor_background.green,
                                                                  (int)style->truecolor_background.blue);
    } else {
      buffer[0] = '\0';
      return;
    }
    if (format_result.success == FALSE) {
      buffer[0] = '\0';
    }
  }
}

void control_color_style_format_close(char *buffer, uint_large buffer_max_length, CColorMode color_mode) {
  if (buffer == NULL || buffer_max_length == 0) {
    return;
  }

  if (color_mode == CCM_NONE) {
    buffer[0] = '\0';
    return;
  }

  nexus_strings_string_copy(buffer, buffer_max_length, "\033[0m");
}

void control_palette_default(CReplPalette *palette) {
  if (palette == NULL) {
    return;
  }

  palette->prompt.ansi_foreground      = 96;
  palette->prompt.truecolor_foreground = nexus_color_rgba8_create_rgb(90, 200, 255);
  palette->prompt.ansi_background      = 0;
  palette->prompt.truecolor_background = nexus_color_rgba8_create(0, 0, 0, 0);

  palette->input.ansi_foreground      = 37;
  palette->input.truecolor_foreground = nexus_color_rgba8_create_rgb(240, 240, 240);
  palette->input.ansi_background      = 0;
  palette->input.truecolor_background = nexus_color_rgba8_create(0, 0, 0, 0);

  palette->command.ansi_foreground      = 32;
  palette->command.truecolor_foreground = nexus_color_rgba8_create_rgb(140, 240, 140);
  palette->command.ansi_background      = 0;
  palette->command.truecolor_background = nexus_color_rgba8_create(0, 0, 0, 0);

  palette->error.ansi_foreground      = 31;
  palette->error.truecolor_foreground = nexus_color_rgba8_create_rgb(255, 120, 120);
  palette->error.ansi_background      = 0;
  palette->error.truecolor_background = nexus_color_rgba8_create(0, 0, 0, 0);

  palette->emphasis.ansi_foreground      = 33;
  palette->emphasis.truecolor_foreground = nexus_color_rgba8_create_rgb(255, 220, 100);
  palette->emphasis.ansi_background      = 0;
  palette->emphasis.truecolor_background = nexus_color_rgba8_create(0, 0, 0, 0);

  palette->comment.ansi_foreground      = 37;
  palette->comment.truecolor_foreground = nexus_color_rgba8_create_rgb(180, 180, 180);
  palette->comment.ansi_background      = 0;
  palette->comment.truecolor_background = nexus_color_rgba8_create(0, 0, 0, 0);
}

static const char *control_color_mode_label(CColorMode color_mode) {
  switch (color_mode) {
  case CCM_ANSI:
    return "ansi";
  case CCM_TRUECOLOR:
    return "truecolor";
  default:
    return "none";
  }
}

static const char *control_color_nexus_capability_label(NexusColorOutputCapability capability) {
  switch (capability) {
  case NCOC_ANSI:
    return "ansi";
  case NCOC_TRUECOLOR:
    return "truecolor";
  default:
    return "none";
  }
}

static void control_color_terminal_sgr_reset(void) {
  (void)nexus_stdio_stdout_write_cstring("\033[0m");
  (void)nexus_stdio_stderr_write_cstring("\033[0m");
  (void)nexus_stdio_stdout_flush();
  (void)nexus_stdio_stderr_flush();
}

static void control_color_diagnostics_log_escaped_sequence(const char *label, const char *sequence) {
  uint_large index;

  if (label == NULL) {
    return;
  }

  if (sequence == NULL) {
    sequence = "";
  }

  (void)nexus_stdio_stderr_write_formatted("  %s_byte_length=%llu\n", label, (unsigned long long)nexus_strings_string_length(sequence));
  (void)nexus_stdio_stderr_write_formatted("  %s_visible=", label);

  for (index = 0; sequence[index] != '\0'; index++) {
    unsigned char character = (unsigned char)sequence[index];

    if (character == 0x1b) {
      (void)nexus_stdio_stderr_write_cstring("<ESC>");
      continue;
    }

    if (character < 32 || character == 127) {
      (void)nexus_stdio_stderr_write_formatted("<0x%02x>", (unsigned)character);
      continue;
    }

    {
      char printable[2];

      printable[0] = (char)character;
      printable[1] = '\0';
      (void)nexus_stdio_stderr_write_cstring(printable);
    }
  }

  (void)nexus_stdio_stderr_write_cstring("\n");
}

static void control_color_diagnostics_log_environment(const char *name) {
  char environment_value[128];

  if (nexus_environment_variable_get(name, environment_value, (uint_large)NEXUS_SIZEOF(environment_value)) == NEXUS_ERROR_NONE) {
    (void)nexus_stdio_stderr_write_formatted("  %s=%s\n", name, environment_value);
    return;
  }

  (void)nexus_stdio_stderr_write_formatted("  %s=(unset)\n", name);
}

void control_color_diagnostics_log(CColorMode color_mode, const CReplPalette *palette) {
  NexusTerminalOutputCapabilities capabilities;
  NexusColorOutputCapability      nexus_capability;
  char                            prompt_open_sequence[64];
  char                            prompt_close_sequence[16];
  char                            emphasis_open_sequence[64];
  const CColorStyle              *prompt_style;
  const CColorStyle              *emphasis_style;

  (void)nexus_stdio_stderr_write_cstring("control: color diagnostics\n");
  control_color_diagnostics_log_environment("TERM");
  control_color_diagnostics_log_environment("COLORTERM");
  control_color_diagnostics_log_environment("NO_COLOR");
  control_color_diagnostics_log_environment("FORCE_COLOR");

  if (nexus_terminal_stdout_capabilities_get(&capabilities) == NEXUS_ERROR_NONE) {
    nexus_capability = nexus_terminal_color_output_capability_get(&capabilities);
    (void)nexus_stdio_stderr_write_formatted("  stdout_is_terminal=%s\n", capabilities.is_terminal == TRUE ? "true" : "false");
    (void)nexus_stdio_stderr_write_formatted("  stdout_is_smart_terminal=%s\n", capabilities.is_smart_terminal == TRUE ? "true" : "false");
    (void)nexus_stdio_stderr_write_formatted("  stdout_color_disabled=%s\n", capabilities.color_disabled == TRUE ? "true" : "false");
    (void)nexus_stdio_stderr_write_formatted("  stdout_color_forced=%s\n", capabilities.color_forced == TRUE ? "true" : "false");
    (void)nexus_stdio_stderr_write_formatted("  nexus_color_capability=%s\n", control_color_nexus_capability_label(nexus_capability));
  } else {
    (void)nexus_stdio_stderr_write_cstring("  nexus_terminal_stdout_capabilities_get failed\n");
  }

  (void)nexus_stdio_stderr_write_formatted("  stdin_is_terminal=%s\n", nexus_stdio_stdin_is_terminal() == TRUE ? "true" : "false");
  (void)nexus_stdio_stderr_write_formatted("  control_color_mode=%s\n", control_color_mode_label(color_mode));

  if (palette == NULL) {
    control_color_terminal_sgr_reset();
    return;
  }

  prompt_style   = &palette->prompt;
  emphasis_style = &palette->emphasis;

  (void)nexus_stdio_stderr_write_formatted("  palette.prompt.ansi_foreground=%u\n", (unsigned)prompt_style->ansi_foreground);
  (void)nexus_stdio_stderr_write_formatted("  palette.prompt.truecolor=(%u,%u,%u)\n", (unsigned)prompt_style->truecolor_foreground.red,
                                           (unsigned)prompt_style->truecolor_foreground.green, (unsigned)prompt_style->truecolor_foreground.blue);
  (void)nexus_stdio_stderr_write_formatted("  palette.emphasis.ansi_foreground=%u\n", (unsigned)emphasis_style->ansi_foreground);
  (void)nexus_stdio_stderr_write_formatted("  palette.emphasis.truecolor=(%u,%u,%u)\n", (unsigned)emphasis_style->truecolor_foreground.red,
                                           (unsigned)emphasis_style->truecolor_foreground.green, (unsigned)emphasis_style->truecolor_foreground.blue);

  control_color_style_format_open(prompt_open_sequence, (uint_large)NEXUS_SIZEOF(prompt_open_sequence), color_mode, prompt_style);
  control_color_style_format_close(prompt_close_sequence, (uint_large)NEXUS_SIZEOF(prompt_close_sequence), color_mode);
  control_color_style_format_open(emphasis_open_sequence, (uint_large)NEXUS_SIZEOF(emphasis_open_sequence), color_mode, emphasis_style);

  control_color_diagnostics_log_escaped_sequence("prompt_open_sequence", prompt_open_sequence);
  control_color_diagnostics_log_escaped_sequence("prompt_close_sequence", prompt_close_sequence);
  control_color_diagnostics_log_escaped_sequence("emphasis_open_sequence", emphasis_open_sequence);

  control_color_terminal_sgr_reset();
}
