#ifndef PROCESSIK_VIEW_H
#define PROCESSIK_VIEW_H

#include <stdbool.h>

#include "command.h"
#include "process.h"
#include "search.h"
#include "sort.h"
#include "system.h"

#define VIEW_HISTORY_SIZE 32
#define VIEW_NOTICE_SIZE  160

typedef struct ViewDialog
{
  bool open;
  char title[48];
  char message[VIEW_NOTICE_SIZE];
  char detail[VIEW_NOTICE_SIZE];
  char confirm[24];
} ViewDialog;

typedef struct ViewState
{
  const ProcessList *processes;
  int *visible;
  int visible_count;
  SystemStats system;
  double cpu_history[VIEW_HISTORY_SIZE];
  int history_count;
  SortKey sort_key;
  int selected;
  int scroll;
  int frame;
  bool loading;
  char notice[VIEW_NOTICE_SIZE];
  bool notice_is_error;
  ViewDialog dialog;
  bool detail_open;
  bool searching;
  char query[SEARCH_QUERY_SIZE];
  pid_t detail_pid;
  char detail_user[32];
  char detail_command[COMMAND_SIZE];
} ViewState;

void view_draw(ViewState *state);

int view_page_size(void);

#endif
