#include <signal.h>

extern volatile sig_atomic_t sigchld_flag;
extern volatile sig_atomic_t fg_pid;

void setup_signals(void);
void reap_children(void);
