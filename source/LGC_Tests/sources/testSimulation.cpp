// SPDX-FileCopyrightText: CERN
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma warning(push)
#pragma warning(disable : 4512)
#include <tut/tut.hpp>
#pragma warning(pop)

#include <filesystem>
#include <fstream>
#include <sstream>

#include <TLGCApp.h>
#include <TLGCData.h>
#include <TReader.h>

#include "TLGCCalculation.h"
#include "Utils.h"
#include "testMixingObservation.h"
#include "testSimulation.h"

namespace tut
{
struct test_simulation
{
	test_simulation() : projTest(std::make_shared<TLGCData>()), r(projTest) {}

	std::shared_ptr<TLGCData> projTest;
	TReader r;
};
typedef test_group<test_simulation> factory;
typedef factory::object object;

} // namespace tut

namespace
{
tut::factory tf("Testing SIMU option");
}

namespace tut
{

template<>
template<>
void object::test<1>()
{
	set_test_name("Testing OBSXYZ Simulation");

	std::stringstream infiler(Simu::OBSXYZ_1);
	projTest->getFileLogger().writeReportHeader("LGC output file");
	bool succesReading = r.read(infiler);
	ensure_equals("Reading file successful", succesReading, true);

	std::string infileLocation = "dummy_string";
	std::string outfileLocation = "C:/Temp/SIMU_OBSXYZ_test.txt";

	TLGCApp testApp(infileLocation, outfileLocation, 80);

	std::shared_ptr<TAStreamFormatter> streamFormatter;
	// Initialize the writer into the output file.
	testApp.initializeStream(projTest, outfileLocation, streamFormatter);

	TSimulationOutputFileWriter fileWriter(streamFormatter.get(), projTest.get());
	std::shared_ptr<TSimulationOutputFileWriter> writerPointer = std::make_shared<TSimulationOutputFileWriter>(fileWriter);
	TLGCCalculation calcul(projTest);
	Behavior success = calcul.computeResults(writerPointer);

	TDataTreeIterator frameIterator = projTest->getTree().begin();
	// go to the first subframe
	frameIterator++;
	std::list<TOBSXYZ> obsxyzMeasurements = frameIterator.node->data->measurements.fOBSXYZ;
	// test if the simulated observations are set consistent with the provisional parameter values
	auto it = obsxyzMeasurements.begin();
	ensure_equals("Observed x coordinate shoule be approximately 0", it->obsValue.getX(), 0.0, 1e-3);
	ensure_equals("Observed y coordinate shoule be approximately -3", it->obsValue.getY(), -3.0, 1e-3);
	ensure_equals("Observed z coordinate shoule be approximately -7", it->obsValue.getZ(), -7.0, 1e-3);
	it++;
	ensure_equals("Observed x coordinate shoule be approximately -1", it->obsValue.getX(), -1.0, 1e-3);
	ensure_equals("Observed y coordinate shoule be approximately -2", it->obsValue.getY(), -2.0, 1e-3);
	ensure_equals("Observed z coordinate shoule be approximately -7", it->obsValue.getZ(), -7.0, 1e-3);
	it++;
	ensure_equals("Observed x coordinate shoule be approximately -1", it->obsValue.getX(), -1.0, 1e-3);
	ensure_equals("Observed y coordinate shoule be approximately -3", it->obsValue.getY(), -3.0, 1e-3);
	ensure_equals("Observed z coordinate shoule be approximately -6", it->obsValue.getZ(), -6.0, 1e-3);

	// Check the estimated Helmert rotation Parameters, they should be roughly 1,3,7,
	// independant of the observed values in the input file
	TAdjustableHelmertTransformation frameTrafo(frameIterator.node->data.get()->frame);
	TransformParameters trafoPar = frameTrafo.getEstParam();

	ensure_equals("Estimated TX should be around 1 m", trafoPar.tX.getMetresValue(), 1.0, 1e-4);
	ensure_equals("Estimated TY should be around 2 m", trafoPar.tY.getMetresValue(), 3.0, 1e-4);
	ensure_equals("Estimated TZ should be around 3 m", trafoPar.tZ.getMetresValue(), 7.0, 1e-4);
}

template<>
template<>
void object::test<2>()
{
	set_test_name("Testing OBSXYZ Simulation without noise");

	std::stringstream infiler(Simu::OBSXYZ_NONOISE);
	projTest->getFileLogger().writeReportHeader("LGC output file");
	bool succesReading = r.read(infiler);
	ensure_equals("Reading file successful", succesReading, true);
	ensure("NONOISE must be set", projTest->getConfig().sim.noNoise);

	std::string infileLocation = "dummy_string";
	std::string outfileLocation = (std::filesystem::temp_directory_path() / "SIMU_OBSXYZ_NONOISE_test.txt").string();

	TLGCApp testApp(infileLocation, outfileLocation, 80);

	std::shared_ptr<TAStreamFormatter> streamFormatter;
	testApp.initializeStream(projTest, outfileLocation, streamFormatter);

	auto writerPointer = std::make_shared<TSimulationOutputFileWriter>(streamFormatter.get(), projTest.get());
	TLGCCalculation calcul(projTest);
	Behavior success = calcul.computeResults(writerPointer);
	ensure("Simulation successful", static_cast<bool>(success));

	TDataTreeIterator frameIterator = projTest->getTree().begin();
	frameIterator++;
	const std::list<TOBSXYZ> &obsxyzMeasurements = frameIterator.node->data->measurements.fOBSXYZ;
	// root points UX, UY, UZ in a frame shifted by (1, 3, 7): observation = root coordinates - (1, 3, 7)
	auto it = obsxyzMeasurements.begin();
	ensure_equals("Observed x of UX", it->obsValue.getX(), 0.0, 1e-12);
	ensure_equals("Observed y of UX", it->obsValue.getY(), -3.0, 1e-12);
	ensure_equals("Observed z of UX", it->obsValue.getZ(), -7.0, 1e-12);
	it++;
	ensure_equals("Observed x of UY", it->obsValue.getX(), -1.0, 1e-12);
	ensure_equals("Observed y of UY", it->obsValue.getY(), -2.0, 1e-12);
	ensure_equals("Observed z of UY", it->obsValue.getZ(), -7.0, 1e-12);
	it++;
	ensure_equals("Observed x of UZ", it->obsValue.getX(), -1.0, 1e-12);
	ensure_equals("Observed y of UZ", it->obsValue.getY(), -3.0, 1e-12);
	ensure_equals("Observed z of UZ", it->obsValue.getZ(), -6.0, 1e-12);

	// noise-free observations reproduce the provisional frame parameters
	TAdjustableHelmertTransformation frameTrafo(frameIterator.node->data.get()->frame);
	TransformParameters trafoPar = frameTrafo.getEstParam();
	ensure_equals("Estimated TX", trafoPar.tX.getMetresValue(), 1.0, 1e-10);
	ensure_equals("Estimated TY", trafoPar.tY.getMetresValue(), 3.0, 1e-10);
	ensure_equals("Estimated TZ", trafoPar.tZ.getMetresValue(), 7.0, 1e-10);
}

template<>
template<>
void object::test<3>()
{
	set_test_name("Testing sim file with zero point sigmas reads back");

	std::stringstream infiler(Simu::POINT_SIGMA_SOBS);
	ensure("Reading input file successful", r.read(infiler));

	std::string outfileLocation = (std::filesystem::temp_directory_path() / "SIMU_POINT_SIGMA_test").string();
	std::shared_ptr<TAStreamFormatter> streamFormatter;
	TLGCApp::initializeStream(projTest, outfileLocation, streamFormatter);
	TLGCApp::writeSimFile(projTest.get(), outfileLocation, streamFormatter);
	streamFormatter.reset();

	std::ifstream simFile(outfileLocation + ".sim");
	ensure("Sim file written", simFile.good());
	std::stringstream simContent;
	simContent << simFile.rdbuf();
	simFile.close();
	// all three points carry sigmas, so they all belong to the *POIN section
	ensure("No *CALA section", simContent.str().find("*CALA") == std::string::npos);
	ensure("No *VXY section", simContent.str().find("*VXY") == std::string::npos);

	auto reread = std::make_shared<TLGCData>();
	TReader rereader(reread);
	ensure("Reading sim file successful", rereader.read(simContent));

	// A: SX SY SZ 0 -> fixed in all coordinates
	const LGCAdjustablePoint &a = reread->getPoints().getObject("A");
	ensure("A fixed", a.isFixed());
	ensure_equals("A unknowns", a.getNumUnkn(), 0);
	// B: all sigmas 1 mm -> free point with three sigma observations
	const LGCAdjustablePoint &b = reread->getPoints().getObject("B");
	ensure_equals("B unknowns", b.getNumUnkn(), 3);
	ensure("B has point sigma", b.hasPointSigma());
	ensure_equals("B sigma X", b.getPointSigmaData().fSigmas[0], 0.001, 1e-12);
	// C: SZ 0 without angles -> Z fixed, X and Y free
	const LGCAdjustablePoint &c = reread->getPoints().getObject("C");
	ensure_equals("C unknowns", c.getNumUnkn(), 2);
	ensure("C Z fixed", c.isCoordinateFixed(2));
	ensure("C X free", !c.isCoordinateFixed(0));
}

} // namespace tut
