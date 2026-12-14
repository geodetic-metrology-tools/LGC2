// SPDX-FileCopyrightText: CERN
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include <Eigen/Dense>

#include <LGCAdjustablePoint.h>
#include <Logger.hpp>
#include <MeasDef.h>
#include <TLSAlgorithm.h>
#include <TLSEvaluator.h>
#include <TReader.h>

#include "TAdjustableHelmertTransformation.h"
#include "TDataAnalyzer.h"
#include "TLOR2LOR.h"
#include "TLSCalcRelativeError.h"
#include "TLSConsistencyCheck.h"
#include "TLSInputMatricesFiller.h"
#include "TLSUniversalMtdComputer.h"

template<typename AdjustableObject>
void setAdjObjFromParamForCollection(LGCAdjustableObjectCollection<AdjustableObject> &collection, const Eigen::VectorXd &para)
{
	for (auto &obj : collection)
	{
		setAdjObjFromParam(obj, para);
	}
}
template<typename AdjustableObject>
void setAdjObjFromParam(AdjustableObject &obj, const Eigen::VectorXd &para)
{
	if (obj.isFixed())
		return;

	for (int idx = obj.getFirstUidx(); idx <= obj.getLastUidx(); ++idx)
	{
		obj.setValue(idx, para(idx));
	}
}
template<typename AdjustableObject>
void fillParamForCollection(const LGCAdjustableObjectCollection<AdjustableObject> &collection, Eigen::VectorXd &para)
{
	for (const auto &obj : collection)
	{
		fillParam(obj, para);
	}
}
template<typename AdjustableObject>
void fillParam(const AdjustableObject &obj, Eigen::VectorXd &para)
{
	if (obj.isFixed())
		return;

	para.middleRows(obj.getFirstUidx(), obj.getNumUnkn()) = obj.getEstVector()(obj.getRelativeUnknIndices());
}

namespace
{
// calls f on every measurement with rows in the observation vector, the points with sigma excluded
template<typename F>
void forEachMeasurement(TLGCData &data, F &&f)
{
	for (auto &node : data.getTree())
	{
		auto &measurements = node->measurements;
		for (auto &tstn : measurements.fTSTN)
			for (auto &rom : tstn->roms)
			{
				for (auto &m : rom->measPLR3D)
					f(m);
				for (auto &m : rom->measANGL)
					f(m);
				for (auto &m : rom->measZEND)
					f(m);
				for (auto &m : rom->measDIST)
					f(m);
				for (auto &m : rom->measDHOR)
					f(m);
				for (auto &m : rom->measECTH)
					f(m);
				for (auto &m : rom->measECDIR)
					f(m);
			}
		for (auto &cam : measurements.fCAM)
		{
			for (auto &m : cam.measUVD)
				f(m);
			for (auto &m : cam.measUVEC)
				f(m);
		}
		for (auto &edm : measurements.fEDM)
			for (auto &m : edm.measDSPT)
				f(m);
		for (auto &level : measurements.fLEVEL)
			for (auto &m : level.measDLEV)
			{
				f(m);
				if (m.dhor)
					f(*m.dhor);
			}
		for (auto &m : measurements.fDVER)
			f(m);
		for (auto &rom : measurements.fORIE)
			for (auto &m : rom.measORIE)
				f(m);
		for (auto &rom : measurements.fECHO)
			for (auto &m : rom.measECHO)
				f(m);
		for (auto &rom : measurements.fECVE)
			for (auto &m : rom.measECVE)
				f(m);
		for (auto &rom : measurements.fECSP)
			for (auto &m : rom.measECSP)
				f(m);
		for (auto &m : measurements.fRADI)
			f(m);
		for (auto &m : measurements.fOBSXYZ)
			f(m);
		for (auto &rom : measurements.fINCLY)
			for (auto &m : rom.measINCLY)
				f(m);
		for (auto &rom : measurements.fROLLY)
			for (auto &m : rom.measROLLY)
				f(m);
		for (auto &rom : measurements.fECWS)
			for (auto &m : rom.measECWS)
				f(m);
		for (auto &rom : measurements.fECWI)
			for (auto &m : rom.measECWI)
				f(m);
		if (measurements.fPDOR.isInitialised())
			f(measurements.fPDOR);
	}
}

std::string describeObservationRow(const TLGCData &data, int row)
{
	const auto line = data.fObsIndexToLineNumber.find(row);
	return "Observation " + std::to_string(row) + (line != data.fObsIndexToLineNumber.end() ? " (input line " + std::to_string(line->second) + ")" : "");
}
} // namespace

TLSEvaluator::TLSEvaluator(std::shared_ptr<TLGCData> data) : iMat(std::make_unique<TLSInputMatrices>())
{
	fData = data;
	fMatFiller = std::make_unique<TLSInputMatricesFiller>(&fData->getTree(), fData->getConfig().referential, *fData);
}

TLSEvaluator::TLSEvaluator(std::stringstream &fileStream) : iMat(std::make_unique<TLSInputMatrices>())
{
	Behavior successCalculation;
	auto project = std::make_shared<TLGCData>();
	TReader r(project);
	if (r.isLgc2File(fileStream))
	{
		bool readSuccess = r.read(fileStream);
		if (!readSuccess)
		{
			throw std::runtime_error("Errors found in the input file.");
		}
	}
	else
	{
		if (!r.readLgc1File(fileStream))
		{
			throw std::runtime_error("Errors found in the input file.");
		}
	}
	TDataAnalyzer analyzer(*project.get());
	bool configSuccess = analyzer.dataConsistent();
	if (!configSuccess)
		throw std::runtime_error("Error during problem initialization");

	fData = project;
	fMatFiller = std::make_unique<TLSInputMatricesFiller>(&fData->getTree(), fData->getConfig().referential, *fData);
}

TLSEvaluator::~TLSEvaluator()
{
}

void TLSEvaluator::checkIsUptoDate() const
{
	if (!isUptoDate)
		throw std::logic_error("Must call evaluate() before using getters");
}

void TLSEvaluator::checkCovarianceValid() const
{
	if (!fCovarianceValid)
		throw std::logic_error("Covariances are available after a successful solve, until the parameters or the observations are set");
}

Eigen::VectorXd TLSEvaluator::getEstParams() const
{
	Eigen::VectorXd result(fData->fUEOIndices.UIndex);
	result.setZero();
	fillParamForCollection(fData->getPoints(), result);
	fillParamForCollection(fData->getAngles(), result);
	fillParamForCollection(fData->getPlanes(), result);
	fillParamForCollection(fData->getLength(), result);
	fillParamForCollection(fData->getLines(), result);
	fillParamForCollection(fData->getSags(), result);
	// frames are not organized in adjustable object collection
	for (auto it(fData->getTree().begin()); it != fData->getTree().end(); ++it)
	{
		const auto &trafo(it.node->data.get()->frame);
		fillParam(trafo, result);
	}

	return result;
}

bool TLSEvaluator::testParameterSetAndGet()
{
	// set, get and compare
	Eigen::VectorXd testPar = Eigen::VectorXd::LinSpaced(fData->fUEOIndices.UIndex, 0.5, 1.5);
	setParameters(testPar);
	Eigen::VectorXd recoveredPar = getEstParams();
	double diffParameters = (testPar - recoveredPar).norm();

	return isZero(diffParameters);
}

bool TLSEvaluator::testEvaluate()
{
	// set a parameter
	Eigen::VectorXd testPar = Eigen::VectorXd::LinSpaced(fData->fUEOIndices.UIndex, 0.5, 1.5);
	setParameters(testPar);
	// evaluate
	bool success = evaluate();
	// recover some data
	try
	{
		Eigen::VectorXd misc = getMisclosure();
		TSparseMatrix A = getAMatrix();
		TSparseMatrix B = getBMatrix();
		TSparseMatrix A2 = getA2Matrix();
		TSparseMatrix P = getPMatrix();
	}
	catch (const std::exception &ex)
	{
		logWarning() << "evaluate() method of evaluator failed";
		success = false;
	}

	return success;
}

Eigen::MatrixXd TLSEvaluator::getFiniteDifferenceA(double finiteDiffEpsilon)
{
	Eigen::VectorXd basePar = getEstParams();
	// compute the Jacobian column by column using finite differences
	Eigen::VectorXd baseEval = getMisclosure();
	Eigen::VectorXd testEval;
	Eigen::VectorXd testPar = basePar;
	Eigen::VectorXd jacobianCol = Eigen::VectorXd::Zero(fData->fUEOIndices.EIndex);
	// the result will be written in a dense matrix object
	Eigen::MatrixXd finiteDiffJacobian = Eigen::MatrixXd::Zero(fData->fUEOIndices.EIndex, fData->fUEOIndices.UIndex);
	for (int j = 0; j < fData->fUEOIndices.UIndex; j++)
	{
		testPar = basePar;
		testPar(j) += finiteDiffEpsilon;
		setParameters(testPar);
		evaluate();
		testEval = getMisclosure();
		jacobianCol = (testEval - baseEval) / finiteDiffEpsilon;
		finiteDiffJacobian.col(j) = jacobianCol;
	}
	return finiteDiffJacobian;
}

bool TLSEvaluator::tryLGCSolve(TVector &solution)
{
	bool success = false;
	Behavior successCalculation;
	// the solve moves the parameters, the evaluated matrices belong to the ones before it
	isUptoDate = false;
	TLSAlgorithm algo(*fData);
	successCalculation = algo.run(*fData, 80);
	if (successCalculation)
	{
		success = true;
		solution = getEstParams();
	}
	fCovarianceValid = success;

	return success;
}

TDenseMatrix TLSEvaluator::getCovarianceBlock(const std::vector<int> &unknowns) const
{
	checkCovarianceValid();
	const int nbUnk = fData->fUEOIndices.UIndex;
	TSparseMatrix J(static_cast<int>(unknowns.size()), nbUnk);
	for (int r = 0; r < static_cast<int>(unknowns.size()); ++r)
	{
		if (unknowns[r] < 0 || unknowns[r] >= nbUnk)
			throw std::out_of_range("Unknown index " + std::to_string(unknowns[r]) + " outside [0, " + std::to_string(nbUnk) + ")");
		J.insert(r, unknowns[r]) = 1.0;
	}
	J.makeCompressed();
	return fData->propagateCovariance(J);
}

TDenseMatrix TLSEvaluator::propagateCovariance(const TSparseMatrix &J) const
{
	checkCovarianceValid();
	return fData->propagateCovariance(J);
}

std::vector<TDenseMatrix> TLSEvaluator::propagateCovarianceBlocks(const TSparseMatrix &J, int blockSize) const
{
	checkCovarianceValid();
	return fData->propagateCovarianceBlocks(J, blockSize);
}

TDenseMatrix TLSEvaluator::getPointCovariance(const std::string &point, const std::string &frame) const
{
	checkCovarianceValid();
	const LGCAdjustablePoint &pt = fData->getPoints().getObject(point);
	return LGCAdjustablePoint::transformCovar(pt, fData.get(), fData->locateNode(frame));
}

TDenseMatrix TLSEvaluator::getRelativeCovariance(const std::string &point1, const std::string &point2, const std::string &frame) const
{
	checkCovarianceValid();
	TVector diff;
	return fData->propagateCovariance(TLSCalcRelativeErrorPoint::differenceDerivative(fData.get(), point1, point2, frame, diff));
}

namespace
{
/// The frame of the k-th of nbPairs point pairs: frames holds one frame for all pairs or one per pair
const std::string &frameOfPair(const std::vector<std::string> &frames, size_t nbPairs, size_t k)
{
	if (frames.size() != 1 && frames.size() != nbPairs)
		throw std::invalid_argument(std::to_string(frames.size()) + " frames given for " + std::to_string(nbPairs) + " point pairs, expected one or one per pair.");
	return frames.size() == 1 ? frames.front() : frames[k];
}
} // namespace

std::vector<TDenseMatrix> TLSEvaluator::getRelativeCovariances(const std::vector<std::pair<std::string, std::string>> &pairs, const std::vector<std::string> &frames) const
{
	checkCovarianceValid();

	// the derivatives of all differences below each other, three rows per pair
	std::vector<Eigen::Triplet<double>> triplets;
	TVector diff;
	for (size_t k = 0; k < pairs.size(); ++k)
		TLSCalcRelativeErrorPoint::addDifferenceDerivative(fData.get(), pairs[k].first, pairs[k].second, frameOfPair(frames, pairs.size(), k), 3 * static_cast<int>(k), triplets, diff);
	TSparseMatrix J(3 * static_cast<int>(pairs.size()), fData->fUEOIndices.UIndex);
	J.setFromTriplets(triplets.begin(), triplets.end());
	return fData->propagateCovarianceBlocks(J, 3);
}

TVector TLSEvaluator::getPointEstimate(const std::string &point, const std::string &frame) const
{
	const LGCAdjustablePoint &pt = fData->getPoints().getObject(point);
	if (!pt.isInitialized())
		throw std::logic_error("Point " + point + " is not known or not initialized.");
	TPositionVector position = pt.getEstimatedValue();
	const TLOR2LOR toFrame(pt.getFrameTreePosition(), fData->locateNode(frame), "pointToFrame");
	toFrame.transform(position);
	return position.toRealVector();
}

TDenseMatrix TLSEvaluator::getRelativeEstimates(const std::vector<std::pair<std::string, std::string>> &pairs, const std::vector<std::string> &frames) const
{
	TDenseMatrix differences(pairs.size(), 3);
	for (size_t k = 0; k < pairs.size(); ++k)
	{
		const std::string &frame = frameOfPair(frames, pairs.size(), k);
		differences.row(k) = getPointEstimate(pairs[k].second, frame) - getPointEstimate(pairs[k].first, frame);
	}
	return differences;
}

Eigen::VectorXd TLSEvaluator::getCalcMeas() const
{
	checkIsUptoDate();
	return fMatFiller->getCalcMeasVctr();
}

Eigen::VectorXd TLSEvaluator::getObservations() const
{
	checkIsUptoDate();
	return fMatFiller->getObsVctr();
}

void TLSEvaluator::setObservations(const Eigen::VectorXd &obs)
{
	const int nbObs = fData->fUEOIndices.OIndex;
	if (obs.size() != nbObs)
		throw std::runtime_error("observation vector has wrong dimension, expected: " + std::to_string(nbObs) + ", actual: " + std::to_string(obs.size()));
	// check every row before changing a measurement
	std::vector<bool> mapped(nbObs, false);
	forEachMeasurement(*fData, [&](auto &meas) { std::fill_n(mapped.begin() + meas.getFirstObservationIndex(), meas.getObsDim(), true); });
	for (const auto &pt : fData->getPoints())
	{
		if (!pt.hasPointSigma())
			continue;
		const pointSigmaData &ptSigma = pt.getPointSigmaData();
		if (!ptSigma.fRelObsIdx.empty())
			std::fill_n(mapped.begin() + ptSigma.firstObsIdx, ptSigma.fRelObsIdx.size(), true);
	}
	for (int row = 0; row < nbObs; ++row)
	{
		if (!mapped[row])
			throw std::logic_error(describeObservationRow(*fData, row) + " belongs to no measurement");
		if (!std::isfinite(obs(row)))
			throw std::invalid_argument(describeObservationRow(*fData, row) + " must be finite");
	}
	isUptoDate = false;
	fCovarianceValid = false;
	forEachMeasurement(*fData, [&](auto &meas) { meas.setObsVector(obs.segment(meas.getFirstObservationIndex(), meas.getObsDim())); });
	for (auto &pt : fData->getPoints())
	{
		if (!pt.hasPointSigma())
			continue;
		pointSigmaData &ptSigma = pt.getPointSigmaData();
		if (ptSigma.fRelObsIdx.empty())
			continue;
		const Eigen::Vector3d rotatedProvisional = ptSigma.fRotMat * pointSigmaData::calcProvisionalVector(pt, fData.get());
		for (int i = 0; i < static_cast<int>(ptSigma.fRelObsIdx.size()); ++i)
		{
			const int j = ptSigma.fRelObsIdx[i];
			ptSigma.fObsOffset(j) = obs(ptSigma.firstObsIdx + i) - rotatedProvisional(j);
		}
	}
}

void TLSEvaluator::setParameters(const Eigen::VectorXd &para)
{
	isUptoDate = false;
	fCovarianceValid = false;
	Eigen::VectorXd globalPar;
	// check if dimension is correct
	if (para.size() != (fData->fUEOIndices.UIndex))
	{
		std::string message;
		message = "variable has wrong dimension, expected: " + std::to_string(fData->fUEOIndices.UIndex) + ", actual: " + std::to_string(para.size());
		throw std::runtime_error(message);
	}
	globalPar = para;
	// go through all adjustable objects, fill in the appropriate values from the parameter vector
	setAdjObjFromParamForCollection(fData->getPoints(), para);
	setAdjObjFromParamForCollection(fData->getAngles(), para);
	setAdjObjFromParamForCollection(fData->getPlanes(), para);
	setAdjObjFromParamForCollection(fData->getLength(), para);
	setAdjObjFromParamForCollection(fData->getLines(), para);
	setAdjObjFromParamForCollection(fData->getSags(), para);
	// frames are not organized in adjustable object collection
	for (auto it(fData->getTree().begin()); it != fData->getTree().end(); ++it)
	{
		TAdjustableHelmertTransformation &trafo(it.node->data.get()->frame);
		setAdjObjFromParam(trafo, para);
	}
}

bool TLSEvaluator::evaluate()
{
	bool success = false;
	if (isUptoDate)
	{
		// nothing to do, results are ready
		return true;
	}
	if (fMatFiller->fillMatrices(fData.get(), iMat.get()))
	{
		// evaluation completed successfully
		isUptoDate = true;
		return true;
	}
	return false;
}

const Eigen::VectorXd &TLSEvaluator::getMisclosure() const
{
	checkIsUptoDate();
	return iMat->getMisclosureVctr();
}

const TSparseMatrix &TLSEvaluator::getAMatrix() const
{
	checkIsUptoDate();
	return iMat->getFirstDgnMtrx();
}

const TSparseMatrix &TLSEvaluator::getBMatrix() const
{
	checkIsUptoDate();
	return iMat->getSecondDgnMtrx();
}

const TSparseMatrix &TLSEvaluator::getInvBMatrix() const
{
	checkIsUptoDate();
	return iMat->getSecondDgnBlockDiagInvMtrx();
}

const Eigen::VectorXd &TLSEvaluator::getConstraintMisclosure() const
{
	checkIsUptoDate();
	return iMat->getCnstrMisclosureVctr();
}

const TSparseMatrix &TLSEvaluator::getA2Matrix() const
{
	checkIsUptoDate();
	return iMat->getCnstrFirstDgnMtrx();
}

const TSparseMatrix &TLSEvaluator::getPMatrix() const
{
	checkIsUptoDate();
	return iMat->getWeightMtrx();
}

const TLSInputMatrices &TLSEvaluator::getInputMatricesRef() const
{
	checkIsUptoDate();
	return *iMat;
}

TLSInputMatrices TLSEvaluator::getInputMatricesCopy()
{
	checkIsUptoDate();
	return *iMat;
}
