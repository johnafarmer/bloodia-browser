// The two things the engine's calls into the app do not carry: ArdiaAppStop and ArdiaAppStartFailureText have no
// context argument, and Blood has no process-wide variables. Both are used on the engine's UI thread alone.
#include <stdint.h>

static uint64_t app;
static uint32_t refusal;

uint64_t bloodia_app(void) { return app; }
void bloodia_set_app(uint64_t handle) { app = handle; }
uint32_t bloodia_refusal(void) { return refusal; }
void bloodia_set_refusal(uint32_t reason) { refusal = reason; }
