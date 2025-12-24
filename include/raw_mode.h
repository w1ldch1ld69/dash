#pragma once

extern struct termios orig_termios;

void enable_raw_mode(void);
void disable_raw_mode(void);