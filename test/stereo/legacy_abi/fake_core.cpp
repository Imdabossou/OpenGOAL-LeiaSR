// A stand-in for SimulatedRealityCore.dll, built with the headers of the LeiaSR SDK.
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

#define COMPILING_DLL_SimulatedRealityCore
#include "sr/core_c.h"

static int g_token;

SRContext newSRContextLensPreference(bool lens_preference) {
  if (getenv("FAKE_SR_NO_SERVICE")) {
    throw std::runtime_error("test: no service");
  }
  if (getenv("FAKE_SR_ODD_THROW")) {
    throw 5;
  }
  printf("new_context %d\n", (int)lens_preference);
  return &g_token;
}
void initializeSRContext(SRContext context) {
  printf("initialize %d\n", context == &g_token);
}
void deleteSRContext(SRContext context) {
  printf("delete_context %d\n", context == &g_token);
}
