#include <asm-generic/errno-base.h>
#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_ARGS 128
#define MAX_CMDS 32
#define MAX_TOKENS 512

typedef struct {
  char *argv[MAX_ARGS];
  int argc;

  char *input;
  char *output;

  int append;
} Command;

typedef struct {
  Command cmds[MAX_CMDS];
  int count;
  int background;
} Pipeline;

static int is_operator(char c) {
  return c == '|' || c == '<' || c == '>' || c == '&';
}

static int parse(char **tokens, int count, Pipeline *pipeline) {
  memset(pipeline, 0, sizeof(*pipeline));

  pipeline->count = 1;
  Command *cmd = &pipeline->cmds[0];

  for (int i = 0; i < count; ++i) {
    char *token = tokens[i];

    if (strcmp(token, "|") == 0) {
      if (cmd->argc == 0 || pipeline->count >= MAX_CMDS)
        return -1;
      cmd->argv[cmd->argc] = NULL;
      cmd = &pipeline->cmds[pipeline->count++];
    } else if (strcmp(token, "<") == 0) {
      if (++i > count || is_operator(tokens[i][0]))
        return -1;
      cmd->input = tokens[i];
    } else if (strcmp(token, ">") == 0 || strcmp(token, ">>") == 0) {
      cmd->append = strcmp(token, ">>") == 0;
      if (++i > count || is_operator(tokens[i][0]))
        return -1;
      cmd->output = tokens[i];
    } else if (strcmp(token, "&") == 0) {
      if (i != count - 1)
        return -1;
      pipeline->background = 1;
    } else {
      if (cmd->argc >= MAX_ARGS - 1)
        return -1;
      cmd->argv[cmd->argc++] = token;
    }
  }
  if (cmd->argc == 0)
    return -1;
  cmd->argv[cmd->argc] = NULL;

  return 0;
}

static void reap_background(void) {
  int status;
  pid_t pid;

  while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
    if (WIFEXITED(status)) {
      printf("[%d] exited with status %d\n", pid, WEXITSTATUS(status));
    }
  }
}

static void free_tokens(char **tokens, int count) {
  for (int i = 0; i < count; ++i)
    free(tokens[i]);
}

static int tokenize(const char *line, char **tokens) {
  int count = 0;
  while (*line) {
    while (isspace((unsigned char)*line))
      line++;
    if (!*line)
      break;

    if (count >= MAX_TOKENS - 1) {
      free_tokens(tokens, count);
      return -1;
    }

    const char *start = line;

    if (is_operator(*line)) {
      if (*line == '>' && line[1] == '>')
        line += 2;
      else
        ++line;
    } else {
      while (*line && !isspace((unsigned char)*line) && !is_operator(*line))
        ++line;
    }

    tokens[count] = strndup(start, (size_t)(line - start));
    if (!tokens[count]) {
      free_tokens(tokens, count);
      return -1;
    }
    ++count;
  }

  tokens[count] = NULL;
  return count;
}

static int execute_builtin(Pipeline *pipeline, int *should_exit) {
  if (pipeline->count != 1 || pipeline->background)
    return -1;
  Command *cmd = &pipeline->cmds[0];

  int is_cd = strcmp(cmd->argv[0], "cd") == 0;
  int is_exit = strcmp(cmd->argv[0], "exit") == 0;

  if (!is_cd && !is_exit)
    return -1;

  if (cmd->input || cmd->output) {
    fprintf(stderr, "Built-in redirection not supported\n");
    return 1;
  }

  if (is_cd) {
    if (cmd->argc > 2) {
      fprintf(stderr, "cd: too many arguments\n");
      return 1;
    }

    const char *path = cmd->argc == 2 ? cmd->argv[1] : getenv("HOME");
    if (!path) {
      fprintf(stderr, "cd: HOME not set\n");
      return 1;
    }
    if (chdir(path) == -1) {
      perror("cd");
      return 1;
    }
    return 0;
  }

  *should_exit = 1;
  return 0;
}

static int wait_child(pid_t pid) {
  int status;
  pid_t result;

  do {
    result = waitpid(pid, &status, 0);
  } while (result == -1 && errno == EINTR);

  if (result == -1) {
    perror("waitpid");
    return 1;
  }

  if (WIFEXITED(status))
    return WEXITSTATUS(status);

  if (WIFSIGNALED(status))
    return 128 + WTERMSIG(status);

  return 1;
}

static int redirect_fd(const char *path, int target, int flags) {
  int fd = open(path, flags, 0666);
  if (fd == -1) {
    perror(path);
    return -1;
  }

  if (dup2(fd, target) == -1) {
    perror("dup2");
    close(fd);
    return -1;
  }

  if (fd != target)
    close(fd);
  return 0;
}

static int apply_redirection(const Command *cmd) {
  if (cmd->input) {
    if (redirect_fd(cmd->input, STDIN_FILENO, O_RDONLY) == -1)
      return -1;
  }
  if (cmd->output) {
    int flags = O_WRONLY | O_CREAT;
    flags |= cmd->append ? O_APPEND : O_TRUNC;
    if (redirect_fd(cmd->output, STDOUT_FILENO, flags) == -1)
      return -1;
  }
  return 0;
}

static int execute_pipeline(Pipeline *pipeline) {
  pid_t pids[MAX_CMDS];

  int created = 0;
  int previous_read = -1;

  for (int i = 0; i < pipeline->count; ++i) {
    int next_pipe[2] = {-1, -1};

    int has_next = i < pipeline->count - 1;

    if (has_next && pipe(next_pipe) == -1) {
      perror("pipe");
      goto failure;
    }

    pid_t pid = fork();

    if (pid == -1) {
      perror("fork");
      if (has_next) {
        close(next_pipe[0]);
        close(next_pipe[1]);
      }
      goto failure;
    }
    if (pid == 0) {
      Command *cmd = &pipeline->cmds[i];
      if (!pipeline->background)
        signal(SIGINT, SIG_DFL);
      if (previous_read != -1) {
        if (dup2(previous_read, STDIN_FILENO) == -1) {
          _exit(1);
        }
        close(previous_read);
      }

      if (has_next) {
        close(next_pipe[0]);
        if (dup2(next_pipe[1], STDOUT_FILENO) == -1)
          _exit(1);
        close(next_pipe[1]);
      }

      if (pipeline->background && i == 0 && !cmd->input) {
        if (redirect_fd("/dev/null", STDIN_FILENO, O_RDONLY) == -1)
          _exit(1);
      }

      if (apply_redirection(cmd) == -1)
        _exit(1);

      execvp(cmd->argv[0], cmd->argv);

      int saved_errno = errno;
      perror(cmd->argv[0]);
      _exit(saved_errno == ENOENT ? 127 : 126);
    }

    pids[created++] = pid;

    if (previous_read != -1) {
      close(previous_read);
    }
    previous_read = -1;

    if (has_next) {
      close(next_pipe[1]);
      previous_read = next_pipe[0];
    }
  }

  if (pipeline->background) {
    printf("[background]");
    for (int i = 0; i < created; ++i)
      printf(" %d", pids[i]);
    printf("\n");
    return 0;
  }

  int status = 0;
  for(int i = 0; i < created; ++i) {
    status = wait_child(pids[i]);
  }

  return status;

failure:
  if (previous_read != -1)
    close(previous_read);

  for (int i = 0; i < created; ++i)
    kill(pids[i], SIGKILL);

  for (int i = 0; i < created; ++i)
    wait_child(pids[i]);


  return 1;
}

int main(void) {
  char *line = NULL;
  size_t capacity = 0;
  int should_exit = 0;
  int last_status = 0;

  signal(SIGINT, SIG_IGN);

  while (!should_exit) {
    reap_background();
    if (isatty(STDIN_FILENO)) {
      printf("msh[%d] -> ", last_status);
      fflush(stdout);
    }
    ssize_t length = getline(&line, &capacity, stdin);

    if (length == -1) {
      if (ferror(stdin)) {
        perror("getline");
        last_status = 1;
      }
      break;
    }

    char *tokens[MAX_TOKENS];

    int count = tokenize(line, tokens);

    if (count < 0) {
      fprintf(stderr, "Tokenization failed\n");
      last_status = 1;
      continue;
    }

    if (count == 0)
      continue;

    Pipeline pipeline;

    if (parse(tokens, count, &pipeline) == -1) {
      fprintf(stderr, "Syntax error\n");
      free_tokens(tokens, count);
      last_status = 2;
      continue;
    }

    int result = execute_builtin(&pipeline, &should_exit);

    if (result == -1)
      result = execute_pipeline(&pipeline);
    last_status = result;
    free_tokens(tokens, count);
  }
  free(line);
  reap_background();
  return last_status;
}
