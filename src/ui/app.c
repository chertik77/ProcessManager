#include "ui/app.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termbox2.h>

#include "clock.h"
#include "control.h"
#include "history.h"
#include "platform/platform.h"
#include "process.h"
#include "search.h"
#include "system.h"
#include "ui/draw.h"
#include "ui/view.h"
#include "user.h"

#define FIRST_SAMPLE_NS 1000000000ULL
#define REFRESH_NS      (HISTORY_INTERVAL_MS * 1000000ULL)
#define FRAME_MS        80
#define NOTICE_NS       3000000000ULL
#define AFTER_SIGNAL_NS 300000000ULL

typedef struct App
{
  ProcessList processes;
  ViewState view;
  unsigned long long sampled_at;
  unsigned long long next_sample_at;
  unsigned long long notice_until;
  pid_t pending_pid;
  ControlAction pending_action;
  char pending_name[PROCESS_NAME_SIZE];
  int visible_capacity;
  bool running;
} App;

static Process *selected_process(App *app)
{
  const ViewState *view = &app->view;

  if (view->loading || view->selected < 0 ||
      view->selected >= view->visible_count)
  {
    return NULL;
  }

  return &app->processes.items[view->visible[view->selected]];
}

static bool select_pid(App *app, pid_t pid)
{
  ViewState *view = &app->view;

  for (int i = 0; i < view->visible_count; i++)
  {
    if (app->processes.items[view->visible[i]].pid == pid)
    {
      view->selected = i;
      return true;
    }
  }

  if (view->selected >= view->visible_count)
  {
    view->selected = view->visible_count > 0 ? view->visible_count - 1 : 0;
  }

  return false;
}

static void update_visible(App *app)
{
  ViewState *view = &app->view;
  int count = app->processes.count;

  if (count > app->visible_capacity)
  {
    int *grown = realloc(view->visible, (size_t)count * sizeof(int));

    if (grown == NULL)
    {
      view->visible_count = 0;
      return;
    }

    view->visible = grown;
    app->visible_capacity = count;
  }

  view->visible_count = 0;

  for (int i = 0; i < count; i++)
  {
    if (search_matches(&app->processes.items[i], view->query))
    {
      view->visible[view->visible_count] = i;
      view->visible_count++;
    }
  }
}

static void apply_query(App *app)
{
  update_visible(app);
  app->view.selected = 0;
  app->view.scroll = 0;
}

static const char *error_text(int error)
{
  return error == CONTROL_PROTECTED ? "protected process" : strerror(error);
}

static void show_notice(App *app, bool is_error)
{
  app->view.notice_is_error = is_error;
  app->notice_until = clock_now_ns() + NOTICE_NS;
}

static void push_history(ViewState *view, double value)
{
  if (view->history_count == VIEW_HISTORY_SIZE)
  {
    memmove(view->cpu_history, view->cpu_history + 1,
            sizeof(double) * (VIEW_HISTORY_SIZE - 1));
    view->history_count--;
  }

  view->cpu_history[view->history_count] = value;
  view->history_count++;
}

static void sample(App *app)
{
  ProcessList next = {NULL, 0};
  SystemStats system;
  unsigned long long now = clock_now_ns();

  if (platform_list_processes(&next) != 0 || platform_read_system(&system) != 0)
  {
    process_list_free(&next);
    return;
  }

  const Process *selected = selected_process(app);
  pid_t pid = selected != NULL ? selected->pid : -1;
  bool first = app->sampled_at == 0;
  bool was_loading = app->view.loading;
  char name[PROCESS_NAME_SIZE] = "";

  if (selected != NULL)
  {
    snprintf(name, sizeof(name), "%s", selected->name);
  }

  if (!first)
  {
    process_list_measure_cpu(&next, &app->processes, now - app->sampled_at);
    push_history(&app->view, system_cpu_percent(&app->view.system, &system));
  }

  process_list_free(&app->processes);
  app->processes = next;
  app->view.system = system;
  app->view.loading = first;
  app->sampled_at = now;
  process_list_sort(&app->processes, app->view.sort_key);
  update_visible(app);

  if (was_loading)
  {
    app->view.selected = 0;
    return;
  }

  if (!select_pid(app, pid) && app->view.detail_open)
  {
    app->view.detail_open = false;
    snprintf(app->view.notice, sizeof(app->view.notice), "%s (PID %d) exited",
             name, pid);
    show_notice(app, false);
  }
}

static void move_selection(App *app, int delta)
{
  int last = app->view.visible_count - 1;
  int selected = app->view.selected + delta;

  if (selected > last)
  {
    selected = last;
  }

  if (selected < 0)
  {
    selected = 0;
  }

  app->view.selected = selected;
}

static void cycle_sort(App *app)
{
  app->view.sort_key = sort_key_next(app->view.sort_key);
  process_list_sort(&app->processes, app->view.sort_key);
  update_visible(app);
  app->view.selected = 0;
  app->view.scroll = 0;
}

static void toggle_pause(App *app)
{
  Process *process = selected_process(app);

  if (process == NULL)
  {
    return;
  }

  bool paused = process->state == 'T';
  const char *verb = paused ? "resume" : "pause";
  int error =
      control_send(process->pid, paused ? CONTROL_RESUME : CONTROL_PAUSE);

  if (error == 0)
  {
    process->state = paused ? 'S' : 'T';
    snprintf(app->view.notice, sizeof(app->view.notice), "%s %s (PID %d)",
             paused ? "Resumed" : "Paused", process->name, process->pid);
  }
  else
  {
    snprintf(app->view.notice, sizeof(app->view.notice), "Can't %s %s: %s",
             verb, process->name, error_text(error));
  }

  show_notice(app, error != 0);
}

static void ask_to_end(App *app, ControlAction action)
{
  const Process *process = selected_process(app);

  if (process == NULL)
  {
    return;
  }

  bool force = action == CONTROL_KILL;

  if (control_is_protected(process->pid))
  {
    snprintf(app->view.notice, sizeof(app->view.notice), "Can't %s %s: %s",
             force ? "kill" : "terminate", process->name,
             error_text(CONTROL_PROTECTED));
    show_notice(app, true);
    return;
  }

  ViewDialog *dialog = &app->view.dialog;

  app->pending_pid = process->pid;
  app->pending_action = action;
  snprintf(app->pending_name, sizeof(app->pending_name), "%s", process->name);

  dialog->open = true;
  snprintf(dialog->title, sizeof(dialog->title), "%s",
           force ? "Force kill this process?" : "Terminate this process?");
  snprintf(dialog->message, sizeof(dialog->message),
           "%s (PID %d) will receive %s.", process->name, process->pid,
           control_signal_name(action));
  snprintf(dialog->detail, sizeof(dialog->detail), "%s",
           force ? "It stops at once and can't clean up."
                 : "It gets a chance to save its work and exit.");
  snprintf(dialog->confirm, sizeof(dialog->confirm), "%s",
           force ? "Kill" : "Terminate");
}

static void confirm_end(App *app)
{
  bool force = app->pending_action == CONTROL_KILL;
  int error = control_send(app->pending_pid, app->pending_action);

  app->view.dialog.open = false;

  if (error == 0)
  {
    snprintf(app->view.notice, sizeof(app->view.notice),
             "Sent %s to %s (PID %d)", control_signal_name(app->pending_action),
             app->pending_name, app->pending_pid);
    app->next_sample_at = clock_now_ns() + AFTER_SIGNAL_NS;
  }
  else
  {
    snprintf(app->view.notice, sizeof(app->view.notice), "Can't %s %s: %s",
             force ? "kill" : "terminate", app->pending_name,
             error_text(error));
  }

  show_notice(app, error != 0);
}

static void handle_dialog_key(App *app, const struct tb_event *event)
{
  if (event->ch == 'y' || event->key == TB_KEY_ENTER)
  {
    confirm_end(app);
  }
  else if (event->ch == 'n' || event->ch == 'q' || event->key == TB_KEY_ESC)
  {
    app->view.dialog.open = false;
  }
  else if (event->key == TB_KEY_CTRL_C)
  {
    app->running = false;
  }
}

static void refresh_detail(App *app)
{
  const Process *process = selected_process(app);

  if (process == NULL || process->pid == app->view.detail_pid)
  {
    return;
  }

  ViewState *view = &app->view;

  view->detail_pid = process->pid;

  if (process->has_uid)
  {
    user_name(process->uid, view->detail_user, sizeof(view->detail_user));
  }
  else
  {
    snprintf(view->detail_user, sizeof(view->detail_user), "unknown");
  }

  if (platform_read_command(process->pid, view->detail_command,
                            sizeof(view->detail_command)) != 0)
  {
    snprintf(view->detail_command, sizeof(view->detail_command), "[%s]",
             process->name);
  }
}

static void handle_search_key(App *app, const struct tb_event *event)
{
  ViewState *view = &app->view;
  size_t length = strlen(view->query);
  uint32_t ch = event->key == TB_KEY_SPACE ? ' ' : event->ch;

  if (event->key == TB_KEY_ENTER)
  {
    view->searching = false;
  }
  else if (event->key == TB_KEY_ESC)
  {
    view->searching = false;
    view->query[0] = '\0';
    apply_query(app);
  }
  else if (event->key == TB_KEY_BACKSPACE || event->key == TB_KEY_BACKSPACE2)
  {
    if (length > 0)
    {
      view->query[length - 1] = '\0';
      apply_query(app);
    }
  }
  else if (event->key == TB_KEY_ARROW_DOWN)
  {
    move_selection(app, 1);
  }
  else if (event->key == TB_KEY_ARROW_UP)
  {
    move_selection(app, -1);
  }
  else if (event->key == TB_KEY_CTRL_C)
  {
    app->running = false;
  }
  else if (ch >= 32 && ch < 127 && length + 1 < sizeof(view->query))
  {
    view->query[length] = (char)ch;
    view->query[length + 1] = '\0';
    apply_query(app);
  }
}

static bool handle_move_key(App *app, const struct tb_event *event)
{
  uint32_t ch = event->ch;
  uint16_t key = event->key;
  int page = view_page_size();
  int all = app->view.visible_count;

  if (ch == 'j' || key == TB_KEY_ARROW_DOWN)
  {
    move_selection(app, 1);
  }
  else if (ch == 'k' || key == TB_KEY_ARROW_UP)
  {
    move_selection(app, -1);
  }
  else if (key == TB_KEY_PGDN)
  {
    move_selection(app, page);
  }
  else if (key == TB_KEY_PGUP)
  {
    move_selection(app, -page);
  }
  else if (ch == 'g' || key == TB_KEY_HOME)
  {
    move_selection(app, -all);
  }
  else if (ch == 'G' || key == TB_KEY_END)
  {
    move_selection(app, all);
  }
  else
  {
    return false;
  }

  return true;
}

static void handle_key(App *app, const struct tb_event *event)
{
  uint32_t ch = event->ch;
  uint16_t key = event->key;

  if (app->view.dialog.open)
  {
    handle_dialog_key(app, event);
    return;
  }

  if (app->view.searching)
  {
    handle_search_key(app, event);
    return;
  }

  if (app->view.detail_open &&
      (ch == 'q' || key == TB_KEY_ESC || key == TB_KEY_ENTER))
  {
    app->view.detail_open = false;
    return;
  }

  if (handle_move_key(app, event))
  {
    return;
  }

  if (key == TB_KEY_ESC && app->view.query[0] != '\0')
  {
    app->view.query[0] = '\0';
    apply_query(app);
  }
  else if (ch == 'q' || key == TB_KEY_ESC || key == TB_KEY_CTRL_C)
  {
    app->running = false;
  }
  else if (ch == '/' && !app->view.detail_open && !app->view.loading)
  {
    app->view.searching = true;
  }
  else if (ch == 's')
  {
    cycle_sort(app);
  }
  else if (key == TB_KEY_ENTER)
  {
    app->view.detail_open = selected_process(app) != NULL;
    app->view.detail_pid = -1;
  }
  else if (ch == 'p')
  {
    toggle_pause(app);
  }
  else if (ch == 'x')
  {
    ask_to_end(app, CONTROL_TERMINATE);
  }
  else if (ch == 'X')
  {
    ask_to_end(app, CONTROL_KILL);
  }
}

static bool supports_truecolor(void)
{
  const char *colorterm = getenv("COLORTERM");

  if (colorterm == NULL)
  {
    return false;
  }

  if (strcmp(colorterm, "truecolor") == 0 || strcmp(colorterm, "24bit") == 0)
  {
    return true;
  }

  return false;
}

int app_run(SortKey sort_key)
{
  if (tb_init() != TB_OK)
  {
    return -1;
  }

  bool truecolor = supports_truecolor();

  tb_set_output_mode(truecolor ? TB_OUTPUT_TRUECOLOR : TB_OUTPUT_256);
  draw_set_truecolor(truecolor);

  App app;

  memset(&app, 0, sizeof(app));
  app.processes.items = NULL;
  app.view.processes = &app.processes;
  app.view.sort_key = sort_key;
  app.view.loading = true;
  app.running = true;

  while (app.running)
  {
    unsigned long long now = clock_now_ns();

    if (now >= app.next_sample_at)
    {
      bool first = app.sampled_at == 0;

      sample(&app);
      app.next_sample_at = now + (first ? FIRST_SAMPLE_NS : REFRESH_NS);
    }

    if (app.notice_until != 0 && now >= app.notice_until)
    {
      app.view.notice[0] = '\0';
      app.notice_until = 0;
    }

    if (app.view.detail_open)
    {
      refresh_detail(&app);
    }

    view_draw(&app.view);
    app.view.frame++;

    struct tb_event event;

    if (tb_peek_event(&event, FRAME_MS) == TB_OK && event.type == TB_EVENT_KEY)
    {
      handle_key(&app, &event);
    }
  }

  tb_shutdown();
  process_list_free(&app.processes);
  free(app.view.visible);
  return 0;
}
