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

		// a different change in every row; a RADI has no observed value, its row stays 0
		Eigen::VectorXd e = Eigen::VectorXd::LinSpaced(L0.size(), 1e-6, 1e-6 * L0.size());
		if (types == "RADI")
		{
			ensure(msg("the rows without observed value are 0").c_str(), L0.cwiseAbs().maxCoeff() == 0.0);
			e.setZero();
		}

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

	// RADI: its row holds no observed value
	std::stringstream radiInput(TestNonTSTN::RADI_INSTR);
	TLSEvaluator radi(radiInput);
	radi.evaluate();
	const Eigen::VectorXd radiW0 = radi.getMisclosure();
	Eigen::VectorXd obs = radi.getObservations();
	ensure("The RADI row is 0.", obs.size() == 1 && obs(0) == 0.0);
	obs(0) = 1e-3;
	ensure("A value for a RADI is refused.", refused(radi, obs));
	ensure("The refused vector changes nothing.", radi.evaluate() && (radi.getMisclosure() - radiW0).cwiseAbs().maxCoeff() == 0.0);

	std::stringstream infiler(pointWithSigma::computation1);
	TLSEvaluator ev(infiler);
	ev.evaluate();
	const Eigen::VectorXd W0 = ev.getMisclosure();
	const Eigen::VectorXd L0 = ev.getObservations();
	ensure("A vector of the wrong size is refused.", refused(ev, Eigen::VectorXd::Zero(L0.size() + 1)));
	for (int row = 0; row < L0.size(); ++row)
	{
		obs = L0;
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

}; // namespace tut
