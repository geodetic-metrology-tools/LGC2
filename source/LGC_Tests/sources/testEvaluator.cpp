// SPDX-FileCopyrightText: CERN
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma warning(push)
#pragma warning(disable : 4512)
#include <tut/tut.hpp>
#pragma warning(pop)

#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <Behavior.h>

#include "MeasDef.h"
#include "TLSEvaluator.h"
#include "TLSInputMatrices.h"
#include "TLSTrustRegionLM.h"
#include "TUVD.h"
#include "TUVEC.h"
#include "testEvaluator.h"
// testing on some input files
#include "testCAM.h"
#include "testCONSI.h"
#include "testINCL.h"
#include "testMixingObservation.h"
#include "testNonTSTNmeas.h"
#include "testPointGroupConstraints.h"
#include "testPointWithSigma.h"

namespace tut
{
struct test_Evaluator
{
	// nothing
};
typedef test_group<test_Evaluator> factory;
typedef factory::object object;
} // namespace tut

namespace
{
tut::factory tf("Test Evaluator");
}

namespace tut
{
template<>
template<>
void object::test<1>()
{
	set_test_name("Testing Evaluator");
	std::stringstream infiler(MixObs::TSTN_FrameContribTest);
	TLSEvaluator myEvaluator(infiler);
	Eigen::VectorXd provVal = myEvaluator.getEstParams();
	bool succes = myEvaluator.testParameterSetAndGet();
	ensure_equals("Problem with setter/getter of evaluator object.", succes, true);

	// test consistency of evaluator (with its derivatives)
	myEvaluator.setParameters(provVal);
	bool evalSuccess = myEvaluator.evaluate();
	ensure_equals("evaluate() method should succeed.", evalSuccess, true);
	Eigen::MatrixXd testJac = myEvaluator.getAMatrix();
	Eigen::MatrixXd finDiffJac = myEvaluator.getFiniteDifferenceA();
	Eigen::MatrixXd difference = testJac - finDiffJac;
	ensure("finite difference Jacobian and symbolic Jacobian should roughly be equal.", difference.norm() < 1e-5);
}
template<>
template<>
void object::test<2>()
{
	set_test_name("Testing Levenberg Marquardt Solver");
	std::stringstream infiler(pointWithSigma::computation1);
	std::shared_ptr<TLSEvaluator> myEvaluator = std::make_shared<TLSEvaluator>(infiler);
	TLSTrustRegionLM::Config defaultConfig;
	TLSTrustRegionLM mySolver(myEvaluator, defaultConfig);
	Eigen::VectorXd provVal = myEvaluator->getEstParams();
	TLSTrustRegionLM::Result result = mySolver.solve(provVal);
	// also solve with LGC
	myEvaluator->setParameters(provVal);
	TVector lgcSol;
	bool lgcSuccess = myEvaluator->tryLGCSolve(lgcSol);

	ensure_equals("Lgc solve method should have succeeded.", lgcSuccess, true);
	ensure("LGC solution and regularized Gauss Newton solution should be equal.", (lgcSol - result.sol).norm() < 1e-8);
}
template<>
template<>
void object::test<3>()
{
	set_test_name("Testing Evaluator over every adjustable object type");
	// Evaluator::allAdjustableTypes carries at least one free parameter of every adjustable
	// object type, see the comments inside the input itself.
	std::stringstream infiler(Evaluator::allAdjustableTypes);

	TLSEvaluator myEvaluator(infiler);
	const TLGCData &data = myEvaluator.getData();

	// Guard the coverage of the test: without a free parameter of a given type the round
	// trip below would silently stop testing that type.
	ensure("Test must hold a free point.", data.getPoints().numUnknowns() > 0);
	ensure("Test must hold a free angle.", data.getAngles().numUnknowns() > 0);
	ensure("Test must hold a free length.", data.getLength().numUnknowns() > 0);
	ensure("Test must hold a free plane.", data.getPlanes().numUnknowns() > 0);
	ensure("Test must hold a free sag element.", data.getSags().numUnknowns() > 0);
	int frameUnknowns = 0;
	for (auto it(data.getTree().begin()); it != data.getTree().end(); ++it)
	{
		const auto &trafo(it.node->data.get()->frame);
		if (!trafo.isFixed())
			frameUnknowns += trafo.getNumUnkn();
	}
	ensure_equals("Test must hold a frame with all 7 helmert parameters free.", frameUnknowns, 7);

	// Every unknown index must survive setParameters() followed by getEstParams().
	ensure_equals("Problem with setter/getter of evaluator object.", myEvaluator.testParameterSetAndGet(), true);
}
template<>
template<>
void object::test<4>()
{
	set_test_name("Observation vector: L + e changes the misclosure W = F(x) - L by -e for every measurement type");
	const std::vector<std::pair<std::string, const char *>> inputs = {
		{"ANGL ZEND DIST OBSXYZ", MixObs::TSTN_FrameContribTest},
		{"PLR3D", Consi::CONSI_keyword_active},
		{"DSPT", pointConstraintTest::constraintDetection_pyramidFull},
		{"DLEV", TestNonTSTN::dlev_4},
		{"ECHO", TestNonTSTN::ECHO_SCALE_READ},
		{"ORIE", TestNonTSTN::ORIE_TRGT_READ},
		{"DVER", TestNonTSTN::DVER_INSTR},
		{"RADI", TestNonTSTN::RADI_INSTR},
		{"PDOR", MixObs::PDOR_1CALA_0},
		{"UVD UVEC", TestCAM::UVEC_HEMISPHERE},
		{"INCLY ROLLY", TestINCL::INCLY_ROLLY_CONTRIBUTION_TEST},
		{"point with sigma", pointWithSigma::computation1},
	};
	for (const auto &[types, input] : inputs)
	{
		const auto msg = [&types = types](const std::string &what) { return types + ": " + what; };
		std::stringstream infiler(input);
		std::unique_ptr<TLSEvaluator> evaluator;
		try
		{
			evaluator = std::make_unique<TLSEvaluator>(infiler);
		}
		catch (const std::exception &ex)
		{
			fail(msg(std::string("the input cannot be loaded: ") + ex.what()).c_str());
		}
		TLSEvaluator &ev = *evaluator;
		ensure(msg("evaluate").c_str(), ev.evaluate());
		const Eigen::VectorXd W0 = ev.getMisclosure();
		const Eigen::VectorXd L0 = ev.getObservations();
		ensure_equals(msg("one value per observation row").c_str(), static_cast<int>(L0.size()), static_cast<int>(ev.getIndices().OIndex));
		const Eigen::VectorXd F0 = ev.getCalcMeas();
		ensure(msg("the input holds observations").c_str(), L0.size() > 0);
		ensure(msg("L and calcMeas are finite").c_str(), L0.allFinite() && F0.allFinite());
		ensure(msg("W = calcMeas - L in every row").c_str(), (F0 - L0 - W0).cwiseAbs().maxCoeff() < 1e-12);

		// a different change in every row
		const Eigen::VectorXd e = Eigen::VectorXd::LinSpaced(L0.size(), 1e-6, 1e-6 * L0.size());

		ev.setObservations(L0 + e);
		ensure(msg("evaluate after setObservations").c_str(), ev.evaluate());
		ensure(msg("every row reads back the value set").c_str(), (ev.getObservations() - L0 - e).cwiseAbs().maxCoeff() < 1e-12);
		ensure(msg("the misclosure changes by -e").c_str(), (ev.getMisclosure() - W0 + e).cwiseAbs().maxCoeff() < 1e-10);
		ensure(msg("calcMeas does not depend on the observations").c_str(), (ev.getCalcMeas() - F0).cwiseAbs().maxCoeff() < 1e-10);

		ev.setObservations(L0);
		ev.evaluate();
		ensure(msg("setting L0 again restores the misclosure").c_str(), (ev.getMisclosure() - W0).cwiseAbs().maxCoeff() < 1e-12);

		// the direction of UVD and UVEC is set from its x and y, z keeps the observed hemisphere
		int nbBehind = 0;
		for (const auto &node : ev.getData().getTree())
			for (const auto &cam : node->measurements.fCAM)
			{
				for (const auto &m : cam.measUVD)
				{
					ensure(msg("UVD z on the observed side").c_str(), m.getVectorValue().getZ().getMetresValue() * m.signUz > 0.0);
					nbBehind += m.signUz < 0.0;
				}
				for (const auto &m : cam.measUVEC)
				{
					ensure(msg("UVEC z on the observed side").c_str(), m.getVectorValue().getZ().getMetresValue() * m.signUz > 0.0);
					nbBehind += m.signUz < 0.0;
				}
			}
		if (types == "UVD UVEC")
			ensure(msg("the input holds observations with negative z").c_str(), nbBehind > 0);
	}
}
template<>
template<>
void object::test<5>()
{
	set_test_name("Observation vector: invalid vectors are refused and change nothing");
	const auto refused = [](TLSEvaluator &ev, const Eigen::VectorXd &obs) {
		try
		{
			ev.setObservations(obs);
		}
		catch (const std::exception &)
		{
			return true;
		}
		return false;
	};

	std::stringstream infiler(pointWithSigma::computation1);
	TLSEvaluator ev(infiler);
	ev.evaluate();
	const Eigen::VectorXd W0 = ev.getMisclosure();
	const Eigen::VectorXd L0 = ev.getObservations();
	ensure("A vector of the wrong size is refused.", refused(ev, Eigen::VectorXd::Zero(L0.size() + 1)));
	for (int row = 0; row < L0.size(); ++row)
	{
		Eigen::VectorXd obs = L0;
		obs(row) = std::numeric_limits<double>::quiet_NaN();
		ensure("NaN for an observation is refused.", refused(ev, obs));
	}
	ensure("The refused vectors change nothing.", ev.evaluate() && (ev.getMisclosure() - W0).cwiseAbs().maxCoeff() == 0.0);
}

template<>
template<>
void object::test<6>()
{
	set_test_name("Calculated measurements: DVER and OBSXYZ at the provisional and at shifted parameters");
	// A fixed at the origin, B unknown at (10, 0, 1); DVER A B = Z(B) - Z(A), OBSXYZ B = the coordinates of B
	std::stringstream infiler(R"(*TITR
calcMeas
*OLOC
*INSTR
*CALA
A 0 0 0
*POIN
B 10 0 1
*DVER
A B 0.5
*OBSXYZ
B 10.1 0.2 0.9 1 1 1
*END
)");
	TLSEvaluator ev(infiler);
	const auto &measurements = ev.getData().getTree().begin()->get()->measurements;
	const int dverRow = measurements.fDVER.front().getFirstObservationIndex();
	const int xyzRow = measurements.fOBSXYZ.front().getFirstObservationIndex();
	const Eigen::VectorXd x = ev.getEstParams();
	ensure("The unknowns are X, Y and Z of B.", x.size() == 3 && (x - Eigen::Vector3d(10.0, 0.0, 1.0)).cwiseAbs().maxCoeff() == 0.0);

	ensure("evaluate", ev.evaluate());
	Eigen::VectorXd F = ev.getCalcMeas();
	ensure_equals("DVER at the provisional values", F(dverRow), 1.0, 1e-12);
	ensure("OBSXYZ at the provisional values", (F.segment<3>(xyzRow) - Eigen::Vector3d(10.0, 0.0, 1.0)).cwiseAbs().maxCoeff() < 1e-12);
	ensure("calcMeas = L + W", (F - ev.getObservations() - ev.getMisclosure()).cwiseAbs().maxCoeff() == 0.0);

	ev.setParameters(x + Eigen::Vector3d(0.1, 0.2, 0.3));
	ensure("evaluate at shifted parameters", ev.evaluate());
	F = ev.getCalcMeas();
	ensure_equals("DVER at the shifted parameters", F(dverRow), 1.3, 1e-12);
	ensure("OBSXYZ at the shifted parameters", (F.segment<3>(xyzRow) - Eigen::Vector3d(10.1, 0.2, 1.3)).cwiseAbs().maxCoeff() < 1e-12);
}

template<>
template<>
void object::test<7>()
{
	set_test_name("Solve: the getters require a new evaluate, which evaluates at the solution");
	// A fixed at height 0, B with the provisional height 0, DVER A B = Z(B) - Z(A) = 1:
	// the misclosure W = F(x) - L is -1 at the provisional height and 0 at the solution Z(B) = 1
	std::stringstream infiler(R"(*TITR
solve
*OLOC
*APRI
*INSTR
*CALA
A 0 0 0
*VZ
B 10 0 0
*DVER 1
A B 1
*END
)");
	TLSEvaluator ev(infiler);
	ensure("evaluate", ev.evaluate());
	ensure("One observation.", ev.getMisclosure().size() == 1);
	ensure_equals("Misclosure at the provisional height", ev.getMisclosure()(0), -1.0, 1e-12);

	TVector solution;
	ensure("solve", ev.tryLGCSolve(solution));
	ensure("The unknown is the height of B.", solution.size() == 1);
	ensure_equals("Height of B", solution(0), 1.0, 1e-9);
	bool refused = false;
	try
	{
		ev.getMisclosure();
	}
	catch (const std::logic_error &)
	{
		refused = true;
	}
	ensure("After the solve the getters require a new evaluate.", refused);
	ensure("evaluate after the solve", ev.evaluate());
	ensure_equals("Misclosure at the solution", ev.getMisclosure()(0), 0.0, 1e-9);
}

template<>
template<>
void object::test<8>()
{
	set_test_name("RADI: observed offset from the line, given by OFFSET or set as observation");
	// P at (10, 20, 0) and Q at (30, 40, 0), each with an OBSXYZ at its provisional position and a RADI, all with 1 mm.
	// The RADI of P has the bearing 0 and calculates -(X - Xprov), its observed offset is 2 mm;
	// the RADI of Q has the bearing 100 gon and calculates Y - Yprov, it has no observed offset.
	std::stringstream infiler(R"(*TITR
radi
*OLOC
*INSTR
*POIN
P 10 20 0
Q 30 40 0
*RADI 1
P 0 OFFSET 0.002
Q 100
*OBSXYZ
P 10 20 0 1 1 1
Q 30 40 0 1 1 1
*END
)");
	TLSEvaluator ev(infiler);
	const auto &radi = ev.getData().getTree().begin()->get()->measurements.fRADI;
	const int rowP = radi.front().getFirstObservationIndex();
	const int rowQ = radi.back().getFirstObservationIndex();
	Eigen::VectorXd provisional(6);
	provisional << 10.0, 20.0, 0.0, 30.0, 40.0, 0.0;
	ensure("The unknowns are X, Y and Z of P and of Q.", ev.getEstParams().size() == 6 && (ev.getEstParams() - provisional).cwiseAbs().maxCoeff() == 0.0);

	ensure("evaluate", ev.evaluate());
	ensure_equals("P: observed offset of the input", ev.getObservations()(rowP), 0.002, 1e-15);
	ensure_equals("Q: no observed offset in the input", ev.getObservations()(rowQ), 0.0);
	ensure_equals("P: misclosure at the provisional position", ev.getMisclosure()(rowP), -0.002, 1e-15);
	ensure_equals("Q: misclosure at the provisional position", ev.getMisclosure()(rowQ), 0.0, 1e-15);

	// X of P is the mean of the OBSXYZ at 0 and of the RADI at -2 mm
	TVector solution;
	ensure("solve", ev.tryLGCSolve(solution));
	ensure_equals("P: X after the adjustment", solution(0), 10.0 - 0.001, 1e-10);
	ensure_equals("Q: Y after the adjustment", solution(4), 40.0, 1e-10);

	// an observed offset of 3 mm for Q: Y of Q is the mean of the OBSXYZ at 0 and of the RADI at +3 mm
	ensure("evaluate after the solve", ev.evaluate());
	Eigen::VectorXd obs = ev.getObservations();
	obs(rowQ) = 0.003;
	ev.setObservations(obs);
	ensure_equals("Q: the offset is stored in the measurement", radi.back().getObsOffset().getMetresValue(), 0.003, 1e-15);
	ensure("solve with the offset set", ev.tryLGCSolve(solution));
	ensure_equals("Q: Y with the offset set", solution(4), 40.0 + 0.0015, 1e-10);
	ensure_equals("P: X with the offset of Q set", solution(0), 10.0 - 0.001, 1e-10);
}

// A at the origin of ROOT and B at (1, 2, 3) in the frame F, each with an OBSXYZ at its position.
// F has its origin at (10, 0, 0) and is turned by 100 gon about Z: its X axis is the -Y axis of ROOT, its Y axis the X axis of ROOT.
const std::string pointInTurnedFrame = R"(*TITR
relative covariances
*OLOC
*APRI
*INSTR
*POIN
A 0 0 0
*OBSXYZ
A 0 0 0 1 1 1
*FRAME F 10 0 0 0 0 100 1
*POIN
B 1 2 3
*OBSXYZ
B 1 2 3 2 3 4
*ENDFRAME
*END
)";

template<>
template<>
void object::test<9>()
{
	set_test_name("Relative covariances of several point pairs, in ROOT and in a turned frame");
	// A in ROOT with an OBSXYZ of 1 mm on every axis, B in the frame F with an OBSXYZ of 2, 3 and 4 mm on the axes of F.
	// F is turned by 100 gon about Z, so the X and Y axes of F are the Y and X axes of ROOT, up to the sign.
	// The two points are independent: the covariance of B - A is the sum of their covariances.
	std::stringstream infiler(pointInTurnedFrame);
	TLSEvaluator ev(infiler);
	TVector solution;
	ensure("solve", ev.tryLGCSolve(solution));

	const auto maxDifference = [](const TDenseMatrix &C, double x, double y, double z) {
		TDenseMatrix expected = TDenseMatrix::Zero(3, 3);
		expected.diagonal() << x, y, z;
		return (C - 1e-6 * expected).cwiseAbs().maxCoeff();
	};
	const std::vector<std::pair<std::string, std::string>> pairs{{"A", "B"}, {"B", "A"}, {"B", "B"}};
	auto C = ev.getRelativeCovariances(pairs, {"ROOT"});
	ensure_equals("one covariance per pair", C.size(), static_cast<size_t>(3));
	ensure("A to B in ROOT: 1 + 9, 1 + 4 and 1 + 16 mm^2", maxDifference(C[0], 10.0, 5.0, 17.0) < 1e-15);
	ensure("B to A in ROOT is the same", maxDifference(C[1], 10.0, 5.0, 17.0) < 1e-15);
	ensure("B to B is zero", maxDifference(C[2], 0.0, 0.0, 0.0) < 1e-15);
	ensure("equal to the single call", (C[0] - ev.getRelativeCovariance("A", "B", "ROOT")).cwiseAbs().maxCoeff() < 1e-18);

	C = ev.getRelativeCovariances(pairs, {"F"});
	ensure("A to B in F: 1 + 4, 1 + 9 and 1 + 16 mm^2", maxDifference(C[0], 5.0, 10.0, 17.0) < 1e-15);

	C = ev.getRelativeCovariances(pairs, {"F", "ROOT", "F"});
	ensure("one frame per pair: F", maxDifference(C[0], 5.0, 10.0, 17.0) < 1e-15);
	ensure("one frame per pair: ROOT", maxDifference(C[1], 10.0, 5.0, 17.0) < 1e-15);

	ensure("no pairs", ev.getRelativeCovariances({}, {"ROOT"}).empty());
	bool refused = false;
	try
	{
		ev.getRelativeCovariances(pairs, {"ROOT", "F"});
	}
	catch (const std::invalid_argument &)
	{
		refused = true;
	}
	ensure("Two frames for three pairs are refused.", refused);
}

template<>
template<>
void object::test<10>()
{
	set_test_name("Coordinates of a point and coordinate differences expressed in a frame");
	std::stringstream infiler(pointInTurnedFrame);
	TLSEvaluator ev(infiler);

	const auto maxDifference = [](const TVector &v, double x, double y, double z) { return (v - Eigen::Vector3d(x, y, z)).cwiseAbs().maxCoeff(); };
	ensure("B in its own frame", maxDifference(ev.getPointEstimate("B", "F"), 1.0, 2.0, 3.0) < 1e-12);
	// X = 10 + Y of F, Y = -X of F
	ensure("B in ROOT", maxDifference(ev.getPointEstimate("B", "ROOT"), 12.0, -1.0, 3.0) < 1e-12);
	// A is 10 m from the origin of F along -X of ROOT, which is -Y of F
	ensure("A in F", maxDifference(ev.getPointEstimate("A", "F"), 0.0, -10.0, 0.0) < 1e-12);

	const std::vector<std::pair<std::string, std::string>> pairs{{"A", "B"}, {"B", "A"}, {"B", "B"}};
	TDenseMatrix D = ev.getRelativeEstimates(pairs, {"ROOT"});
	ensure_equals("one row per pair", static_cast<int>(D.rows()), 3);
	ensure("B - A in ROOT", maxDifference(D.row(0).transpose(), 12.0, -1.0, 3.0) < 1e-12);
	ensure("A - B in ROOT", maxDifference(D.row(1).transpose(), -12.0, 1.0, -3.0) < 1e-12);
	ensure("B - B", maxDifference(D.row(2).transpose(), 0.0, 0.0, 0.0) < 1e-12);
	D = ev.getRelativeEstimates(pairs, {"F", "ROOT", "F"});
	ensure("B - A in F: (1, 2, 3) - (0, -10, 0)", maxDifference(D.row(0).transpose(), 1.0, 12.0, 3.0) < 1e-12);
	ensure("A - B in ROOT, one frame per pair", maxDifference(D.row(1).transpose(), -12.0, 1.0, -3.0) < 1e-12);

	// B moved by 1 mm along X of F moves by -1 mm along Y of ROOT; the unknowns are X, Y, Z of A and of B
	Eigen::VectorXd par = ev.getEstParams();
	ensure_equals("six unknowns", static_cast<int>(par.size()), 6);
	par(3) += 0.001;
	ev.setParameters(par);
	ensure("B in ROOT at the new parameters", maxDifference(ev.getPointEstimate("B", "ROOT"), 12.0, -1.001, 3.0) < 1e-12);

	ensure_equals("no pairs", static_cast<int>(ev.getRelativeEstimates({}, {"ROOT"}).rows()), 0);
	bool refused = false;
	try
	{
		ev.getRelativeEstimates(pairs, {"ROOT", "F"});
	}
	catch (const std::invalid_argument &)
	{
		refused = true;
	}
	ensure("Two frames for three pairs are refused.", refused);
	refused = false;
	try
	{
		ev.getPointEstimate("C", "ROOT");
	}
	catch (const std::exception &)
	{
		refused = true;
	}
	ensure("An unknown point is refused.", refused);
}

}; // namespace tut
