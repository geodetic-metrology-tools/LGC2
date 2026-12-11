// SPDX-FileCopyrightText: CERN
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma warning(push)
#pragma warning(disable : 4512)
#include <tut/tut.hpp>
#pragma warning(pop)

#include <TLGCData.h>
#include <TReader.h>

#include "TLGCCalculation.h"
#include "testFrameWithSigma.h"

namespace tut
{
struct test_frameWithSigma
{
	test_frameWithSigma() : projTest(std::make_shared<TLGCData>()), reader(projTest) {}
	std::shared_ptr<TLGCData> projTest;
	TReader reader;

	const TTreeEntry &node(const std::string &frame) const { return *projTest->locateNode(frame).node->data.get(); }

	/// TRUE if reading the given *FRAME line in an otherwise valid file succeeds
	static bool readFrameLine(const std::string &frameLine)
	{
		auto proj = std::make_shared<TLGCData>();
		TReader frameReader(proj);
		std::stringstream input("*TITR\nt\n*OLOC\n*INSTR\n*CALA\nA 0 0 0\n" + frameLine + "\n*ENDFRAME\n*END\n");
		return frameReader.read(input);
	}

	void compute(const char *input)
	{
		std::stringstream infiler(input);
		ensure_equals("Reading file successful", reader.read(infiler), true);
		TLGCCalculation calcul(projTest);
		std::shared_ptr<TSimulationOutputFileWriter> fileWriter(nullptr);
		ensure_equals("Calculation successful", calcul.computeResults(fileWriter).code(), Behavior::BehaviorCode::ERR_noError);
	}
};
typedef test_group<test_frameWithSigma> factory;
typedef factory::object object;
} // namespace tut

namespace
{
tut::factory tf("Test frame with sigmas");
}

namespace tut
{
template<>
template<>
void object::test<1>()
{
	set_test_name("Reading frame definitions with sigma");
	std::stringstream input(
		"*TITR\nt\n*OLOC\n*INSTR\n*CALA\nA 0 0 0\n*FRAME F 1 2 3 4 5 6 1.5 TX TY RZ SCL STX 1 SRZ 10 SSCL 2 SLAVE G\n*ENDFRAME\n*FRAME NOSIGMA 0 0 0 0 0 0 1 "
		"TX\n*ENDFRAME\n*END\n");
	ensure_equals("Reading file successful", reader.read(input), true);

	const TTreeEntry &f = node("F");
	ensure_equals("TX is free", f.frame.isTranslationFixed(0), false);
	ensure_equals("TY is free", f.frame.isTranslationFixed(1), false);
	ensure_equals("TZ is fixed", f.frame.isTranslationFixed(2), true);
	ensure_equals("RX is fixed", f.frame.isRotationFixed(0), true);
	ensure_equals("RZ is free", f.frame.isRotationFixed(2), false);
	ensure_equals("SCL is free", f.frame.isScaleFixed(), false);
	ensure_equals("F has a priori sigmas", f.hasFramePrior(), true);

	// sigmas in mm, cc and ppm, stored in m, rad and unitless; the a priori value is the input value
	ensure_distance("sigma TX", f.framePriors[0].sigma, 1e-3, 1e-15);
	ensure_equals("TY has no a priori sigma", f.framePriors[1].sigma, 0.0);
	ensure_distance("sigma RZ", f.framePriors[5].sigma, 10.0 * M_PI / 2e6, 1e-15);
	ensure_distance("sigma SCL", f.framePriors[6].sigma, 2e-6, 1e-15);
	ensure_distance("a priori TX", f.framePriors[0].value, 1.0, 1e-15);
	ensure_distance("a priori RZ", f.framePriors[5].value, 6.0 * M_PI / 200.0, 1e-15);
	ensure_distance("a priori SCL", f.framePriors[6].value, 1.5, 1e-15);
	ensure_equals("NOSIGMA has no a priori sigma", node("NOSIGMA").hasFramePrior(), false);

	// sigmas must be positive and need a value
	ensure_equals("valid line", readFrameLine("*FRAME F 0 0 0 0 0 0 1 RX SRX 5"), true);
	ensure_equals("zero sigma", readFrameLine("*FRAME F 0 0 0 0 0 0 1 TX STX 0"), false);
	ensure_equals("negative sigma", readFrameLine("*FRAME F 0 0 0 0 0 0 1 RY SRY -1"), false);
	ensure_equals("missing sigma", readFrameLine("*FRAME F 0 0 0 0 0 0 1 TZ STZ"), false);

	// a sigma is only allowed on a free parameter
	ensure_equals("sigma on a fixed translation", readFrameLine("*FRAME F 0 0 0 0 0 0 1 STX 1"), false);
	ensure_equals("sigma on a fixed rotation", readFrameLine("*FRAME F 0 0 0 0 0 0 1 RX SRY 1"), false);
	ensure_equals("sigma on a fixed scale", readFrameLine("*FRAME F 0 0 0 0 0 0 1 SSCL 1"), false);
}

template<>
template<>
void object::test<2>()
{
	set_test_name("Computation with frames with sigma");
	compute(frameWithSigma::computation);

	// weighted mean of the a priori TX = 0 and the observed TX = 2 mm, equal weights
	const auto &fObs = node("F_OBS").frame;
	ensure_distance("TX of F_OBS", fObs.getEstTranslation(0).getMetresValue(), 1e-3, 1e-12);
	ensure_distance("sigma TX of F_OBS", fObs.getEstimatedPrecisionTransl(0).getMetresValue(), sqrt(0.5) * 1e-3, 1e-12);

	// parameters observed only by their a priori value keep it, with its sigma
	const auto &fOnly = node("F_ONLY").frame;
	ensure_distance("RZ of F_ONLY", fOnly.getEstRotation(2).getGonsValue(), 12.5, 1e-12);
	ensure_distance("sigma RZ of F_ONLY", fOnly.getEstimatedPrecisionRot(2).getRadiansValue(), 20.0 * M_PI / 2e6, 1e-15);
	ensure_distance("SCL of F_ONLY", fOnly.getEstScale(), 1.00001, 1e-15);
	ensure_distance("sigma SCL of F_ONLY", fOnly.getEstimatedPrecisionScale(), 3e-6, 1e-15);
}

template<>
template<>
void object::test<3>()
{
	set_test_name("Frames with sigma in slave groups");
	compute(frameWithSigma::slave);

	// G1: a priori TX of the master, observed TX of the slave
	for (const std::string frame : {"M1", "S1"})
	{
		ensure_distance("TX of " + frame, node(frame).frame.getEstTranslation(0).getMetresValue(), 1e-3, 1e-12);
		ensure_distance("sigma TX of " + frame, node(frame).frame.getEstimatedPrecisionTransl(0).getMetresValue(), sqrt(0.5) * 1e-3, 1e-12);
	}
	// G2: a priori TX of both frames
	for (const std::string frame : {"M2", "S2"})
	{
		ensure_distance("TX of " + frame, node(frame).frame.getEstTranslation(0).getMetresValue(), 1.5e-3, 1e-12);
		ensure_distance("sigma TX of " + frame, node(frame).frame.getEstimatedPrecisionTransl(0).getMetresValue(), sqrt(0.5) * 1e-3, 1e-12);
	}

	// the master and slave freedoms have to agree
	ensure_equals("sigma on the slave, TX free in the master", readFrameLine("*FRAME M 0 0 0 0 0 0 1 TX SLAVE G\n*ENDFRAME\n*FRAME S 0 0 0 0 0 0 1 TX STX 1 SLAVE G"), true);
	ensure_equals("sigma on the slave, TX fixed in the master", readFrameLine("*FRAME M 0 0 0 0 0 0 1 TY SLAVE G\n*ENDFRAME\n*FRAME S 0 0 0 0 0 0 1 TX TY STX 1 SLAVE G"), false);
}
} // namespace tut
