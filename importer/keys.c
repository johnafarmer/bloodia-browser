#include "keys.h"
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

// Makes the pipe: `ends[0]` stays with the one who may call the question off, `ends[1]` goes to the one who asks.
int bloodia_wait_open(int *mine, int *theirs) {
    int ends[2];
    if (pipe(ends)) return 0;
    fcntl(ends[0], F_SETFD, FD_CLOEXEC);
    fcntl(ends[1], F_SETFD, FD_CLOEXEC);
    *mine = ends[0];
    *theirs = ends[1];
    return 1;
}

void bloodia_wait_close(int end) { if (end >= 0) close(end); }

// Whether the one with the first end has closed it. macOS says so only to one who asks for something.
int bloodia_wait_over(int theirs) {
    struct pollfd end = {.fd = theirs, .events = POLLIN};
    return poll(&end, 1, 0) > 0;
}
