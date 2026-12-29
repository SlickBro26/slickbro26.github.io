#include "gauge_config.h"
#include <assert.h>
#include <math.h>
#include <string.h>
int main(void) {
 gauge_config_reset_slot(1); gauge_config_reset_slot(2);
 gauge_config_t *b=&gauge_settings[1], *t=&gauge_settings[2];
 b->warn_high=10; gauge_set_unit(b,1); assert(fabsf(b->warn_high-68.94757f)<0.001f); assert(fabsf(gauge_convert(b,-10)+68.94757f)<0.001f);
 gauge_set_unit(b,0); assert(fabsf(b->warn_high-10)<0.001f);
 gauge_set_unit(t,1); assert(fabsf(gauge_convert(t,212)-100)<0.001f); assert(!strcmp(gauge_unit(t),"C")); assert(!strcmp(gauge_unit(b),"PSI"));
 gauge_config_t m={.channel=7,.max_value=300}; gauge_set_unit(&m,1); assert(fabsf(gauge_convert(&m,100)-14.50377f)<0.001f); assert(isnan(gauge_convert(&m,NAN)));
 gauge_config_t rpm={.channel=0}; gauge_set_unit(&rpm,1); assert(!rpm.alternate_unit);
 return 0;
}
