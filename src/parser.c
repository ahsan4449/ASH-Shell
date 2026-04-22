/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * File: parser.c — Command-line parser implementation.
 *
 * Memory: ZERO dynamic allocation. All pointers reference the caller's buffer.
 */

#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE

#include "../include/parser.h"

int ash_parse_pipeline(char *input, ash_pipeline_t *pipeline)
{
    char *saveptr_pipe = NULL;
    char *segment;
    int count = 0;

    if (input == NULL || pipeline == NULL) return -1;
    pipeline->num_commands = 0;

    /* strtok_r: reentrant version — safe for nested tokenization */
    segment = strtok_r(input, "|", &saveptr_pipe);

    while (segment != NULL && count < ASH_MAX_PIPES) {
        if (ash_parse_command(segment, &pipeline->commands[count]) != 0)
            return -1;
        if (pipeline->commands[count].argc > 0)
            count++;
        segment = strtok_r(NULL, "|", &saveptr_pipe);
    }

    pipeline->num_commands = count;
    return (count == 0) ? -1 : 0;
}

int ash_parse_command(char *segment, ash_command_t *cmd)
{
    char *saveptr_tok = NULL;
    char *token;

    if (segment == NULL || cmd == NULL) return -1;
    memset(cmd, 0, sizeof(ash_command_t));

    token = strtok_r(segment, " \t\n\r", &saveptr_tok);

    while (token != NULL) {
        if (strcmp(token, ">>") == 0) {
            token = strtok_r(NULL, " \t\n\r", &saveptr_tok);
            if (!token) { fprintf(stderr, "ASH: syntax error near '>>'\n"); return -1; }
            cmd->output_redir.type = REDIR_APPEND;
            cmd->output_redir.filename = token;
        } else if (strcmp(token, ">") == 0) {
            token = strtok_r(NULL, " \t\n\r", &saveptr_tok);
            if (!token) { fprintf(stderr, "ASH: syntax error near '>'\n"); return -1; }
            cmd->output_redir.type = REDIR_OUTPUT;
            cmd->output_redir.filename = token;
        } else if (strcmp(token, "<") == 0) {
            token = strtok_r(NULL, " \t\n\r", &saveptr_tok);
            if (!token) { fprintf(stderr, "ASH: syntax error near '<'\n"); return -1; }
            cmd->input_redir.type = REDIR_INPUT;
            cmd->input_redir.filename = token;
        } else if (strcmp(token, "2>>") == 0) {
            token = strtok_r(NULL, " \t\n\r", &saveptr_tok);
            if (!token) { fprintf(stderr, "ASH: syntax error near '2>>'\n"); return -1; }
            cmd->error_redir.type = REDIR_ERR_APPEND;
            cmd->error_redir.filename = token;
        } else if (strcmp(token, "2>") == 0) {
            token = strtok_r(NULL, " \t\n\r", &saveptr_tok);
            if (!token) { fprintf(stderr, "ASH: syntax error near '2>'\n"); return -1; }
            cmd->error_redir.type = REDIR_ERR_OUTPUT;
            cmd->error_redir.filename = token;
        } else if (strcmp(token, "&") == 0) {
            cmd->background = 1;
        } else {
            if (cmd->argc >= ASH_MAX_ARGS - 1) {
                fprintf(stderr, "ASH: too many arguments\n");
                return -1;
            }
            /* No strdup needed — input buffer outlives the command */
            cmd->args[cmd->argc++] = token;
        }
        token = strtok_r(NULL, " \t\n\r", &saveptr_tok);
    }

    /* NULL-terminate for execvp() which expects argv ending with NULL */
    cmd->args[cmd->argc] = NULL;
    return 0;
}
