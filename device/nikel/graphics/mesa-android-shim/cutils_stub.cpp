#include <cutils/properties.h>
#include <cutils/trace.h>
#include <string.h>
#include <sys/system_properties.h>

extern "C" {

/*
 * Mesa's Android platform only needs a few cutils symbols.  Use the real
 * bionic property store instead of returning an empty string.
 */
int
property_get(const char *key, char *value, const char *default_value)
{
   int len = __system_property_get(key, value);

   if (len <= 0 && default_value) {
      strncpy(value, default_value, PROP_VALUE_MAX - 1);
      value[PROP_VALUE_MAX - 1] = '\0';
      len = (int)strlen(value);
   }
   return len;
}

void atrace_begin_body(const char *name) { (void)name; }
void atrace_end_body(void) { }
void atrace_init(void) { }
uint64_t atrace_get_enabled_tags(void) { return ATRACE_TAG_NOT_READY; }

}
