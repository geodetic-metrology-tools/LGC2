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
// A: point with sigma in Z only, B: one DVER above A, C: point with a full a-priori covariance matrix.
// Without redundancy every point with sigma is estimated exactly at its simulated observed position.
char const *const POINT_SIGMA = R"(*TITR
SIMU of points with sigma
*OLOC
*SIMU 3 1
*INSTR
*POIN
A 0 0 0 SX 0 SY 0 SZ 1
C 5 5 5 APRICOV MAT(4e-6,1e-6,0,1e-6,2e-6,0,0,0,1e-6)
*VZ
B 10 0 0
*DVER 1
A B 0
*END
)";

// B is the orientation point of the PDOR; C and D have a RADI of bearing 0, which calculates -(X - Xprov); D is a point with sigma
char const *const RADI_PDOR = R"(*TITR
SIMU of RADI and PDOR
*OLOC
*PREC 7
*SIMU 3 1
*INSTR
*PDOR
B
*CALA
A 0 0 0
*POIN
B 100 100 0
C 50 0 0
D 0 50 0 SX 1 SY 1 SZ 1
*RADI 1
C 0
D 0
*OBSXYZ
B 100 100 0 1 1 1
C 50 0 0 1 1 1
*END
)";
} // namespace Simu
#endif
