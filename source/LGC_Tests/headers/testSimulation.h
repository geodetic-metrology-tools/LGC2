/*
 * SPDX-FileCopyrightText: CERN
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _SimuTest
#define _SimuTest

/*Non TSTN and non CAM tests, like levelling, DLEV, ECHO, DVER, etc.*/
namespace Simu
{
char const *const OBSXYZ_1 = R"(*TITR
OBSXYZ sim test
*OLOC
*SIMU 1 0
*INSTR
*CALA
UX  1 0 0
UY  0 1 0
UZ  0 0 1
*FRAME test 1 3 7 0 0 0 1 TX TY TZ
*OBSXYZ
UX  1 2 3  0.0001  0.0001  0.0001
UY  4 5 6  0.0001  0.0001  0.0001
UZ  7 8 9  0.0001  0.0001  0.0001
*ENDFRAME
*END
)";

char const *const OBSXYZ_NONOISE = R"(*TITR
OBSXYZ sim test without noise
*OLOC
*SIMU 1 0 NONOISE
*INSTR
*CALA
UX  1 0 0
UY  0 1 0
UZ  0 0 1
*FRAME test 1 3 7 0 0 0 1 TX TY TZ
*OBSXYZ
UX  1 2 3  0.0001  0.0001  0.0001
UY  4 5 6  0.0001  0.0001  0.0001
UZ  7 8 9  0.0001  0.0001  0.0001
*ENDFRAME
*END
)";

char const *const POINT_SIGMA_SOBS = R"(*TITR
point sigma sim file test
*OLOC
*SIMU 1 0
*SOBS
*INSTR
*POLAR AT40x   RRR   0.000000000   0.000000000   0.000000000   0.000000000
RRR   2.000000000   2.000000000   0.015000000   1.000000000   0   0.000000000   0.000000000   0.000000000   0.000000000   0.000000000
*POIN
A 0 0 0 SX 0 SY 0 SZ 0
B 1 0 0 SX 1 SY 1 SZ 1
C 0 1 0 SX 1 SY 1 SZ 0
*END
)";
} // namespace Simu
#endif
