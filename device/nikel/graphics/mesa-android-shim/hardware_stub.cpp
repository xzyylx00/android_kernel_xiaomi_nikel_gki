#include <errno.h>
#include <hardware/hardware.h>

extern "C" {

/*
 * There is no vendor gralloc HAL on this unit.  Returning -ENOENT makes
 * Mesa/u_gralloc fall back to its null gralloc instead of following an
 * uninitialised module pointer.
 */
int
hw_get_module(const char *id, const struct hw_module_t **module)
{
   (void)id;
   if (module)
      *module = NULL;
   return -ENOENT;
}

}
