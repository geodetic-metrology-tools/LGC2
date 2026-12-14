/*
 * SPDX-FileCopyrightText: CERN
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef TLS_EVALUATOR
#define TLS_EVALUATOR

// SURVEYLIB
#include <Behavior.h>
#include <TALSComputer.h>
// LGC
#include <memory>
#include <string>
#include <vector>

#include <Eigen/Dense>

#include <TLSConsistencyCheck.h>
#include <TLSResultsMatricesExtractor.h>
#include <TVAbstractAlgorithm.h>

#include "TLSInputMatricesFiller.h"

/*!
\ingroup Evaluator
\brief For evaluating the mathematical models at arbitrary values
original LS problem: min |PV|^2 s.t. F(x,L+V)=0 (& C(x)=0)
for iterative GN method in LGC, inputMatrixFiller evaluates
main parts:
- "A-matrix" A = dF/dx(x,L)
- constraint A matrix A2 = dC/dx(x)
- "Misclosure" W = F(x,L)(=F(x)-L for the relevant parametric case)
- constraint misclosure C = F(x)
*/

class TLSEvaluator
{
public:
	// construct with a prepared project data
	TLSEvaluator(std::shared_ptr<TLGCData> data);
	// construct with a lgc input file
	TLSEvaluator(std::stringstream &fileStream);

	~TLSEvaluator();

	// setting and getting the parameter vector
	void setParameters(const Eigen::VectorXd &para);
	Eigen::VectorXd getEstParams() const;
	bool testParameterSetAndGet();
	bool testEvaluate();
	// compute finite differenc matrices, default finite difference step = 1e-6 (mainly used for testing)
	Eigen::MatrixXd getFiniteDifferenceA(double finiteDiffEpsilon = 1e-6);

	// this will attempt a normal LGC solve operation; the getters of the evaluation then require a new evaluate()
	bool tryLGCSolve(TVector &solution);

	// coordinates of a point expressed in frame, at the current parameters
	TVector getPointEstimate(const std::string &point, const std::string &frame) const;
	// coordinate differences second - first of point pairs at the current parameters, one row per pair;
	// frames holds the frame the differences are expressed in, one for all pairs or one per pair
	TDenseMatrix getRelativeEstimates(const std::vector<std::pair<std::string, std::string>> &pairs, const std::vector<std::string> &frames) const;

	// covariances of the last successful tryLGCSolve, unknowns in the order of getEstParams();
	// they throw std::logic_error before a successful solve and after setParameters or setObservations
	// Qxx(unknowns, unknowns)
	TDenseMatrix getCovarianceBlock(const std::vector<int> &unknowns) const;
	// J * Qxx * J^T, J with one column per unknown
	TDenseMatrix propagateCovariance(const TSparseMatrix &J) const;
	// diagonal blocks of J * Qxx * J^T, one for every blockSize consecutive rows of J
	std::vector<TDenseMatrix> propagateCovarianceBlocks(const TSparseMatrix &J, int blockSize) const;
	// 3 x 3 covariance of the coordinates of a point expressed in frame
	TDenseMatrix getPointCovariance(const std::string &point, const std::string &frame) const;
	// 3 x 3 covariance of the coordinate difference point2 - point1 expressed in frame
	TDenseMatrix getRelativeCovariance(const std::string &point1, const std::string &point2, const std::string &frame) const;
	// 3 x 3 covariances of the coordinate differences second - first of many point pairs, computed together;
	// frames holds the frame the differences are expressed in, one for all pairs or one per pair
	std::vector<TDenseMatrix> getRelativeCovariances(const std::vector<std::pair<std::string, std::string>> &pairs, const std::vector<std::string> &frames) const;
	// observation vector L of the misclosure W = F(x) - L, in the order of the observation indices (radians, metres);
	// a point with sigma contributes its observed coordinates rotMat x_obs, equal to rotMat x_prov for the input as read;
	// a RADI contributes the observed offset of its point from the line, 0 unless given. Requires evaluate()
	Eigen::VectorXd getObservations() const;
	// sets L. Requires a new evaluate() and invalidates the covariances
	void setObservations(const Eigen::VectorXd &obs);
	// calculated measurements F(x) at the evaluated parameters, in the order of the observation indices;
	// an angle is given on the branch of its observation, so that W = F(x) - L holds in every row. Requires evaluate()
	Eigen::VectorXd getCalcMeas() const;
	// triggers evaluation at the current set parameter
	bool evaluate();
	// functions evaluations at current parameter (whch can be controlled by get/set)
	const Eigen::VectorXd &getMisclosure() const;
	const TSparseMatrix &getAMatrix() const;
	const TSparseMatrix &getBMatrix() const;
	const TSparseMatrix &getInvBMatrix() const;
	const Eigen::VectorXd &getConstraintMisclosure() const;
	const TSparseMatrix &getA2Matrix() const;
	const TSparseMatrix &getPMatrix() const;
	const UEOIndices getIndices() const { return fData->fUEOIndices; };

	// observation index to input file line number mapping
	const std::map<int, int> &getObsIndexToLineNumber() const { return fData->fObsIndexToLineNumber; }

	// access to project data (for Python bindings)
	const TLGCData &getData() const { return *fData; }

	// get the whole inputmatrices object
	const TLSInputMatrices &getInputMatricesRef() const;
	// get a copy
	TLSInputMatrices getInputMatricesCopy();

private:
	// indicates that results are ready for access
	bool isUptoDate{false};
	// helper method
	void checkIsUptoDate() const;
	// true from a successful tryLGCSolve until the parameters or the observations are set
	bool fCovarianceValid{false};
	void checkCovarianceValid() const;

	// a pointer to the data for manipulating parameters
	std::shared_ptr<TLGCData> fData;
	std::unique_ptr<TLSInputMatricesFiller> fMatFiller;
	std::unique_ptr<TLSInputMatrices> iMat;
};

#endif
