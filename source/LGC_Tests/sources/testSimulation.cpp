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
#include "TLSEvaluator.h"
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
	set_test_name("Testing the simulation of points with sigma");
	std::stringstream infiler(Simu::POINT_SIGMA);
	projTest->getFileLogger().writeReportHeader("LGC output file");
	ensure_equals("Reading file successful", r.read(infiler), true);
	std::string outfileLocation = (std::filesystem::temp_directory_path() / "SIMU_POINT_SIGMA_test.txt").string();
	TLGCApp testApp("dummy_string", outfileLocation, 80);
	std::shared_ptr<TAStreamFormatter> streamFormatter;
	testApp.initializeStream(projTest, outfileLocation, streamFormatter);
	auto writerPointer = std::make_shared<TSimulationOutputFileWriter>(streamFormatter.get(), projTest.get());
	TLGCCalculation calcul(projTest);
	ensure("Simulation successful", static_cast<bool>(calcul.computeResults(writerPointer)));

	// the data holds the last simulation
	const auto offsetOf = [this](const std::string &name) { return projTest->getPoints().getObject(name).getPointSigmaData().fObsOffset; };
	const auto shiftOf = [this](const std::string &name) {
		const LGCAdjustablePoint &pt = projTest->getPoints().getObject(name);
		return Eigen::Vector3d((pt.getEstimatedValue() - pt.getProvisionalValue()).toRealVector());
	};
	// A: X and Y are fixed by sigma 0 and get no noise, Z is simulated
	const Eigen::Vector3d offsetA = offsetOf("A");
	ensure_equals("A: no simulated X", offsetA(0), 0.0);
	ensure_equals("A: no simulated Y", offsetA(1), 0.0);
	ensure("A: simulated Z", offsetA(2) != 0.0);
	ensure_equals("A: Z estimated at its simulated observation", shiftOf("A")(2), offsetA(2), 1e-12);
	// C: correlated noise in all three coordinates, the point is estimated at its simulated observation
	const Eigen::Vector3d offsetC = offsetOf("C");
	ensure("C: simulated X, Y and Z", (offsetC.array() != 0.0).all());
	ensure("C: estimated at its simulated observation", (shiftOf("C") - offsetC).cwiseAbs().maxCoeff() < 1e-12);
	// B: one DVER above A
	const TDVER &dver = projTest->getTree().begin()->get()->measurements.fDVER.front();
	ensure_equals("B: Z(B) - Z(A) equals the simulated DVER", shiftOf("B")(2) - shiftOf("A")(2), dver.getDistance().getMetresValue(), 1e-12);
}

template<>
template<>
void object::test<4>()
{
	set_test_name("Testing the simulation of RADI and PDOR and their simulation file");
	std::stringstream infiler(Simu::RADI_PDOR);
	projTest->getFileLogger().writeReportHeader("LGC output file");
	ensure_equals("Reading file successful", r.read(infiler), true);
	std::string outfileLocation = (std::filesystem::temp_directory_path() / "SIMU_RADI_PDOR_test.txt").string();
	TLGCApp testApp("dummy_string", outfileLocation, 80);
	std::shared_ptr<TAStreamFormatter> streamFormatter;
	testApp.initializeStream(projTest, outfileLocation, streamFormatter);
	auto writerPointer = std::make_shared<TSimulationOutputFileWriter>(streamFormatter.get(), projTest.get());
	TLGCCalculation calcul(projTest);
	ensure("Simulation successful", static_cast<bool>(calcul.computeResults(writerPointer)));

	// the data holds the last simulation
	const auto shiftOf = [this](const std::string &name) {
		const LGCAdjustablePoint &pt = projTest->getPoints().getObject(name);
		return Eigen::Vector3d((pt.getEstimatedValue() - pt.getProvisionalValue()).toRealVector());
	};
	const auto &measurements = projTest->getTree().begin()->get()->measurements;
	const double offsetC = measurements.fRADI.front().getObsOffset().getMetresValue();
	const double offsetD = measurements.fRADI.back().getObsOffset().getMetresValue();
	ensure("C and D: simulated offsets", offsetC != 0.0 && offsetD != 0.0 && offsetC != offsetD);

	// C: X is the mean of its simulated OBSXYZ and of its simulated RADI, which calculates -(X - Xprov)
	const double obsShiftC = measurements.fOBSXYZ.back().obsValue.getX().getMetresValue() - 50.0;
	ensure_equals("C: X estimated between its two observations", shiftOf("C")(0), (obsShiftC - offsetC) / 2, 1e-12);

	// D: X is the mean of its simulated coordinate and of its simulated RADI
	const Eigen::Vector3d pointOffsetD = projTest->getPoints().getObject("D").getPointSigmaData().fObsOffset;
	ensure_equals("D: X estimated between its two observations", shiftOf("D")(0), (pointOffsetD(0) - offsetD) / 2, 1e-12);

	// PDOR: the bearing from A to B is 50 gon at the provisional coordinates and simulated with 1e-7 gon; B is estimated on it
	const double bearing = measurements.fPDOR.getBearing().getRadiansValue();
	const double pi = 3.14159265358979323846;
	ensure("PDOR: simulated bearing", bearing != pi / 4 && std::abs(bearing - pi / 4) < 1e-8);
	const LGCAdjustablePoint &B = projTest->getPoints().getObject("B");
	ensure_equals("B: estimated on the simulated bearing", std::atan2(B.getEstimatedValue().getX().getMetresValue(), B.getEstimatedValue().getY().getMetresValue()), bearing, 1e-10);

	// the simulation file holds the simulated observations, with the 7 digits of *PREC
	const std::string simFileLocation = (std::filesystem::temp_directory_path() / "SIMU_RADI_PDOR_test.sim").string();
	ensure("Simulation file written", TLGCApp::writeLGCFile(projTest, simFileLocation));
	std::stringstream simFile;
	simFile << std::ifstream(simFileLocation).rdbuf();
	TLSEvaluator reread(simFile);
	const auto &rereadMeasurements = reread.getData().getTree().begin()->get()->measurements;
	ensure_equals("File: offset of C", rereadMeasurements.fRADI.front().getObsOffset().getMetresValue(), offsetC, 1e-7);
	ensure_equals("File: bearing of the PDOR", rereadMeasurements.fPDOR.getBearing().getRadiansValue(), bearing, 2e-11);
	// D is written at its observed position X = Xprov + its simulated coordinate offset; its RADI line passes through that position,
	// so the written offset is the simulated one plus the coordinate offset
	ensure_equals("File: X of D", reread.getData().getPoints().getObject("D").getProvisionalValue().getX().getMetresValue(), pointOffsetD(0), 1e-7);
	ensure_equals("File: offset of D", rereadMeasurements.fRADI.back().getObsOffset().getMetresValue(), offsetD + pointOffsetD(0), 1e-7);
}

} // namespace tut
