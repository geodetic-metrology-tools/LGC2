/*
 * SPDX-FileCopyrightText: CERN
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _LGC_TESTS_FRAMEWITHSIGMA_H
#define _LGC_TESTS_FRAMEWITHSIGMA_H

namespace frameWithSigma
{
// A is fixed at the origin of ROOT, so its coordinates in a frame with free TX are (-TX, 0, 0).
// F_OBS: a priori TX = 0 +- 1 mm and an observation of A saying TX = 2 mm +- 1 mm -> TX = 1 mm, sigma sqrt(1/2) mm
// F_ONLY: RZ and SCL are only observed by their a priori values -> estimates and sigmas equal the a priori values and sigmas
char const *const computation = R"(*TITR
frame with sigma
*OLOC
*INSTR
*CALA
A 0 0 0
*FRAME F_OBS 0 0 0 0 0 0 1 TX STX 1
*OBSXYZ
A -0.002 0 0 1 1 1
*ENDFRAME
*FRAME F_ONLY 0 0 0 0 0 12.5 1.00001 RZ SCL SRZ 20 SSCL 3
*OBSXYZ
A 0 0 0 1 1 1
*ENDFRAME
*END
)";

// The two frames of the slave group G1 share TX. The master has an a priori TX = 0 +- 1 mm, the slave observes A at TX = 2 mm +- 1 mm
// -> TX = 1 mm in both frames, sigma sqrt(1/2) mm.
// The two frames of the slave group G2 have an a priori TX each, 0 and 3 mm +- 1 mm, and no other observation of TX
// -> TX = 1.5 mm in both frames, sigma sqrt(1/2) mm.
char const *const slave = R"(*TITR
frame with sigma and slave frames
*OLOC
*INSTR
*CALA
A 0 0 0
*FRAME M1 0 0 0 0 0 0 1 TX STX 1 SLAVE G1
*ENDFRAME
*FRAME S1 0 0 0 0 0 0 1 TX SLAVE G1
*OBSXYZ
A -0.002 0 0 1 1 1
*ENDFRAME
*FRAME M2 0 0 0 0 0 0 1 TX STX 1 SLAVE G2
*ENDFRAME
*FRAME S2 0.003 0 0 0 0 0 1 TX STX 1 SLAVE G2
*ENDFRAME
*END
)";
} // namespace frameWithSigma

#endif // _LGC_TESTS_FRAMEWITHSIGMA_H
