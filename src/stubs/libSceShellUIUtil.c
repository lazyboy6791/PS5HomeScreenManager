/* Link stub for libSceShellUIUtil.sprx, which the payload SDK does not ship. The Makefile builds it, and it never runs: it only
 * gives the linker the two names platform_ps5.c uses and records the module as needed. The console's own module is loaded at
 * the start, like every other one Home Screen Manager links, and the calls go there. */

int sceShellUIUtilInitialize(void) { return 0; }

int sceShellUIUtilLaunchByUri(const char *uri, void *param) {
  (void)uri;
  (void)param;
  return 0;
}
