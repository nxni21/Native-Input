// Native desktop dialogs. Called with the panel lock held; the game thread
// never waits for the user, and filenames never pass through a shell.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>

extern char **environ;
static _Atomic pid_t pickerPid;
static int pickerRead = -1;
static bool pickerImport;

static void openPicker(bool importing) {
  if (pickerPid)
    return;
  char *home = getenv("HOME");
  if (!home)
    home = "/";
  char start[4096], filename[4120];
  snprintf(start, sizeof start, "%s/%s", home, importing ? "" : "export.txt");
  snprintf(filename, sizeof filename, "--filename=%s", start);
  char *title = importing ? "Native Input 2.0 — Import bindings"
                          : "Native Input 2.0 — Export bindings";
  char *kde[] = {"/usr/bin/kdialog",
                 "--title",
                 title,
                 importing ? "--getopenfilename" : "--getsavefilename",
                 start,
                 "*.txt",
                 NULL};
  char *gtk[] = {"/usr/bin/zenity",
                 "--file-selection",
                 "--title",
                 title,
                 filename,
                 "--file-filter=Keybindings | *.txt",
                 importing ? NULL : "--save",
                 NULL};
  char *desktop = getenv("XDG_CURRENT_DESKTOP");
  bool preferKDE = desktop && strstr(desktop, "KDE");
  int fd[2];
  if (pipe2(fd, O_CLOEXEC | O_NONBLOCK) != 0) {
    strcpy(info, "Cannot start the file picker.");
    return;
  }
  posix_spawn_file_actions_t actions;
  int err = posix_spawn_file_actions_init(&actions);
  pid_t pid = 0;
  if (!err) {
    err = posix_spawn_file_actions_adddup2(&actions, fd[1], STDOUT_FILENO);
    if (!err) {
      for (int i = 0; i < 2; i++) {
        char **args = (preferKDE != (i != 0)) ? kde : gtk;
        err = posix_spawn(&pid, args[0], &actions, NULL, args, environ);
        if (!err)
          break;
      }
    }
    posix_spawn_file_actions_destroy(&actions);
  }
  close(fd[1]);
  if (err) {
    close(fd[0]);
    strcpy(info, "File picker unavailable. Install KDialog or Zenity.");
    return;
  }
  pickerRead = fd[0];
  pickerImport = importing;
  pickerPid = pid;
  strcpy(info, "Choose a file in the desktop dialog.");
}

static void pollPicker(void) {
  if (!pickerPid)
    return;
  pthread_mutex_lock(&lock);
  int status = 0;
  pid_t pid = pickerPid;
  pid_t result = pid ? waitpid(pid, &status, WNOHANG) : 0;
  if (!result || (result < 0 && errno == EINTR)) {
    pthread_mutex_unlock(&lock);
    return;
  }
  char file[4098];
  ssize_t n = read(pickerRead, file, sizeof file - 1);
  close(pickerRead);
  pickerRead = -1;
  menu = true;
  tab = 3;
  edit = searching = false;
  drag = 0;
  if (result < 0 || !WIFEXITED(status) || WEXITSTATUS(status) > 1) {
    strcpy(info, "File picker failed to open or exited unexpectedly.");
  } else if (WEXITSTATUS(status) == 1) {
    strcpy(info, "Cancelled. Bindings unchanged.");
  } else if (n < 2 || file[0] != '/' || file[n - 1] != '\n' ||
             memchr(file, '\n', n - 1)) {
    strcpy(info, "Select one local text file.");
  } else {
    file[--n] = 0;
    if (!pickerImport && !strchr(strrchr(file, '/') + 1, '.') && n < 4092)
      strcat(file, ".txt");
    const char *ext = strrchr(file, '.');
    struct stat a, b;
    if (!ext || strcasecmp(ext, ".txt"))
      strcpy(info, "Choose a .txt file.");
    else if (pickerImport) {
      if (!shareBindings(file, true))
        strcpy(info, "Choose a complete jf-touch.txt or 2.0 export.");
      else if (validBindings(nextRows,false)) {
        char backup[4130];
        snprintf(backup, sizeof backup, "%s.before-import", path);
        if (!writeProfile(backup, rows))
          strcpy(info, "Backup failed. Bindings unchanged.");
        else
          applyBindings(nextRows);
      }
    } else if (!stat(path, &a) && !stat(file, &b) && a.st_dev == b.st_dev &&
               a.st_ino == b.st_ino)
      strcpy(info, "Choose a different file from your active bindings.");
    else
      strcpy(info, shareBindings(file, false)
                       ? "Active keybindings exported."
                       : "Could not save the selected file.");
  }
  pickerPid = 0;
  pthread_mutex_unlock(&lock);
}
static void stopPicker(void) {
  pthread_mutex_lock(&lock);
  pid_t pid = pickerPid;
  if (pid > 0) {
    if (waitpid(pid, NULL, WNOHANG) == 0) {
      kill(pid, SIGKILL);
      while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {
      }
    }
    close(pickerRead);
    pickerRead = -1;
    pickerPid = 0;
  }
  pthread_mutex_unlock(&lock);
}
