/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * A systems-level project focusing on Linux Process Management
 * and Kernel Interfacing.
 *
 * File: parser.h
 * Purpose: Declarations for the command-line parser module.
 *          The parser transforms raw user input strings into structured
 *          ash_pipeline_t objects that the executor can process.
 */

#ifndef ASH_PARSER_H
#define ASH_PARSER_H

#include "ash.h"

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_parse_pipeline()
 *
 * Parses a raw input string into a pipeline structure. Handles:
 *   - Splitting by pipe '|' characters
 *   - Tokenizing each command segment into arguments
 *   - Detecting I/O redirection operators (<, >, >>, 2>, 2>>)
 *   - Detecting background execution operator (&)
 *
 * Parameters:
 *   input    - Mutable string buffer (will be modified by strtok).
 *              Caller retains ownership and must not free until
 *              pipeline execution is complete.
 *   pipeline - Output pipeline structure to populate.
 *
 * Returns:
 *   0 on success, -1 on parse error (e.g., missing redirection filename).
 *
 * Memory:
 *   No dynamic allocation is performed. All pointers in the resulting
 *   pipeline point into the original 'input' buffer.
 * ───────────────────────────────────────────────────────────────────────────── */
int ash_parse_pipeline(char *input, ash_pipeline_t *pipeline);

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_parse_command()
 *
 * Parses a single command segment (no pipes) into an ash_command_t.
 * Handles argument tokenization and redirection extraction.
 *
 * Parameters:
 *   segment - Mutable string for one command segment.
 *   cmd     - Output command structure to populate.
 *
 * Returns:
 *   0 on success, -1 on parse error.
 * ───────────────────────────────────────────────────────────────────────────── */
int ash_parse_command(char *segment, ash_command_t *cmd);

#endif /* ASH_PARSER_H */
