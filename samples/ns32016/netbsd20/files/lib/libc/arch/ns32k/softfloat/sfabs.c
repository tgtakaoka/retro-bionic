/*	$NetBSD$	*/

/*
 * fabs() without an FPU: clear the sign.
 */

#include <sys/types.h>
#include <machine/endian.h>
#include <math.h>

double
fabs(double x)
{
	union { double d; u_int32_t w[2]; } u;

	u.d = x;
	u.w[_QUAD_HIGHWORD] &= 0x7fffffff;
	return (u.d);
}
