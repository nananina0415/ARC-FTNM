#ifndef ROGUE_NNIX_SIGNAL_H
#define ROGUE_NNIX_SIGNAL_H
enum { SIGINT = 2 };
typedef void (*signal_handler)(int);
#define SIG_DFL ((signal_handler)0)
static inline signal_handler signal(int sig, signal_handler handler)
{
    (void)sig; (void)handler; return SIG_DFL;
}
#endif
