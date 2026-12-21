/*	$NetBSD$	*/

/*
 * The rounding mode of the software floating point, as FLT_ROUNDS.
 */

#include <sys/types.h>
#include <ieeefp.h>

int __flt_rounds __P((void));

int
__flt_rounds(void)
{
	switch (fpgetround()) {
	case FP_RZ:
		return (0);
	case FP_RP:
		return (2);
	case FP_RM:
		return (3);
	default:
		return (1);
	}
}
