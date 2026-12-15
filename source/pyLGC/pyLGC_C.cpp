// SPDX-FileCopyrightText: CERN
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "pyLGC_C.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <LGCAdjustablePoint.h>
#include <TAdjustableHelmertTransformation.h>
#include <TLGCData.h>
#include <TLSEvaluator.h>
#include <TSparseMatrix.h>
#include <TVAdjustableObject.h>
#include <UEOIndices.h>

#include "Version.h"

static thread_local std::string lastError;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static void eigenVecToArray(const Eigen::VectorXd &vec, double **out, int *len)
{
	*len = static_cast<int>(vec.size());
	*out = new double[*len];
	std::copy(vec.data(), vec.data() + *len, *out);
}

static int denseToArray(const Eigen::MatrixXd &mat, double **out, int *outRows, int *outCols)
{
	*outRows = static_cast<int>(mat.rows());
	*outCols = static_cast<int>(mat.cols());
	*out = new double[mat.size()];
	Eigen::Map<Eigen::Matrix<double, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>>(*out, mat.rows(), mat.cols()) = mat;
	return 0;
}

/// Square blocks of one size, row-major one after the other in a new array
static double *blocksToArray(const std::vector<Eigen::MatrixXd> &blocks, int blockSize)
{
	typedef Eigen::Matrix<double, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor> TRowMajorMatrix;
	double *out = new double[blocks.size() * blockSize * blockSize];
	for (size_t i = 0; i < blocks.size(); ++i)
		Eigen::Map<TRowMajorMatrix>(out + i * blockSize * blockSize, blockSize, blockSize) = blocks[i];
	return out;
}

static std::vector<std::pair<std::string, std::string>> toPairs(const char *const *first, const char *const *second, int nPairs)
{
	std::vector<std::pair<std::string, std::string>> pairs;
	pairs.reserve(nPairs);
	for (int i = 0; i < nPairs; ++i)
		pairs.emplace_back(first[i], second[i]);
	return pairs;
}

static int extractSparse(const TSparseMatrix &mat, int **outRows, int **outCols, double **outVals, int *outNnz, int *outNrows, int *outNcols)
{
	int nnz = static_cast<int>(mat.nonZeros());
	*outNnz = nnz;
	*outNrows = static_cast<int>(mat.rows());
	*outNcols = static_cast<int>(mat.cols());

	std::unique_ptr<int[]> rows(new int[nnz]);
	std::unique_ptr<int[]> cols(new int[nnz]);
	std::unique_ptr<double[]> vals(new double[nnz]);

	int idx = 0;
	for (int k = 0; k < mat.outerSize(); ++k)
		for (TSparseMatrix::InnerIterator it(mat, k); it; ++it)
		{
			rows[idx] = static_cast<int>(it.row());
			cols[idx] = static_cast<int>(it.col());
			vals[idx] = it.value();
			++idx;
		}
	*outRows = rows.release();
	*outCols = cols.release();
	*outVals = vals.release();
	return 0;
}

#define EV(handle) (*static_cast<TLSEvaluator *>(handle))
#define ADJ(handle) (*static_cast<TVAdjustableObject *>(handle))

#define CATCH_ERR \
	catch (const std::exception &ex) \
	{ \
		lastError = ex.what(); \
		return -1; \
	} \
	catch (...) \
	{ \
		lastError = "Unknown error"; \
		return -1; \
	}
#define CATCH_NULL \
	catch (const std::exception &ex) \
	{ \
		lastError = ex.what(); \
		return nullptr; \
	} \
	catch (...) \
	{ \
		lastError = "Unknown error"; \
		return nullptr; \
	}

// ---------------------------------------------------------------------------
// C API
// ---------------------------------------------------------------------------

extern "C"
{
	const char *lgcGetLastError(void)
	{
		return lastError.c_str();
	}

	const char *lgcGetLGCVersion(void)
	{
		static const std::string version = getLGCVersion();
		return version.c_str();
	}

	void lgcFreeDoubleArray(double *ptr)
	{
		delete[] ptr;
	}
	void lgcFreeIntArray(int *ptr)
	{
		delete[] ptr;
	}

	// --- Evaluator lifecycle ---------------------------------------------------

	LGCEvaluator lgcEvaluatorCreate(const char *filePath)
	{
		try
		{
			std::ifstream file(std::filesystem::u8path(filePath));
			if (!file.is_open())
			{
				lastError = std::string("Cannot open file: ") + filePath;
				return nullptr;
			}
			std::stringstream ss;
			ss << file.rdbuf();
			return new TLSEvaluator(ss);
		}
		CATCH_NULL
	}

	void lgcEvaluatorDestroy(LGCEvaluator ev)
	{
		delete static_cast<TLSEvaluator *>(ev);
	}

	// --- Evaluation & parameters -----------------------------------------------

	int lgcEvaluatorEvaluate(LGCEvaluator ev)
	{
		try
		{
			return EV(ev).evaluate() ? 1 : 0;
		}
		CATCH_ERR
	}

	int lgcEvaluatorSetParameters(LGCEvaluator ev, const double *data, int len)
	{
		try
		{
			Eigen::VectorXd params = Eigen::Map<const Eigen::VectorXd>(data, len);
			EV(ev).setParameters(params);
			return 0;
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetEstimatedParameters(LGCEvaluator ev, double **outData, int *outLen)
	{
		try
		{
			eigenVecToArray(EV(ev).getEstParams(), outData, outLen);
			return 0;
		}
		CATCH_ERR
	}

	// --- Indices ---------------------------------------------------------------

	int lgcEvaluatorGetProblemDimensions(LGCEvaluator ev, int *u, int *e, int *o, int *c)
	{
		try
		{
			UEOIndices idx = EV(ev).getIndices();
			*u = idx.UIndex;
			*e = idx.EIndex;
			*o = idx.OIndex;
			*c = idx.CIndex;
			return 0;
		}
		CATCH_ERR
	}

	// --- Vectors ---------------------------------------------------------------

	int lgcEvaluatorGetMisclosure(LGCEvaluator ev, double **outData, int *outLen)
	{
		try
		{
			eigenVecToArray(EV(ev).getMisclosure(), outData, outLen);
			return 0;
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetConstraintMisclosure(LGCEvaluator ev, double **outData, int *outLen)
	{
		try
		{
			eigenVecToArray(EV(ev).getConstraintMisclosure(), outData, outLen);
			return 0;
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetObservations(LGCEvaluator ev, double **outData, int *outLen)
	{
		try
		{
			eigenVecToArray(EV(ev).getObservations(), outData, outLen);
			return 0;
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetCalcMeas(LGCEvaluator ev, double **outData, int *outLen)
	{
		try
		{
			eigenVecToArray(EV(ev).getCalcMeas(), outData, outLen);
			return 0;
		}
		CATCH_ERR
	}

	int lgcEvaluatorSetObservations(LGCEvaluator ev, const double *data, int len)
	{
		try
		{
			EV(ev).setObservations(Eigen::Map<const Eigen::VectorXd>(data, len));
			return 0;
		}
		CATCH_ERR
	}

	// --- Sparse matrices -------------------------------------------------------

	int lgcEvaluatorGetFirstDesignMatrix(LGCEvaluator ev, int **outRows, int **outCols, double **outVals, int *outNnz, int *outNrows, int *outNcols)
	{
		try
		{
			return extractSparse(EV(ev).getAMatrix(), outRows, outCols, outVals, outNnz, outNrows, outNcols);
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetSecondDesignMatrix(LGCEvaluator ev, int **outRows, int **outCols, double **outVals, int *outNnz, int *outNrows, int *outNcols)
	{
		try
		{
			return extractSparse(EV(ev).getBMatrix(), outRows, outCols, outVals, outNnz, outNrows, outNcols);
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetConstraintDesignMatrix(LGCEvaluator ev, int **outRows, int **outCols, double **outVals, int *outNnz, int *outNrows, int *outNcols)
	{
		try
		{
			return extractSparse(EV(ev).getA2Matrix(), outRows, outCols, outVals, outNnz, outNrows, outNcols);
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetWeightMatrix(LGCEvaluator ev, int **outRows, int **outCols, double **outVals, int *outNnz, int *outNrows, int *outNcols)
	{
		try
		{
			return extractSparse(EV(ev).getPMatrix(), outRows, outCols, outVals, outNnz, outNrows, outNcols);
		}
		CATCH_ERR
	}

	// --- Solve -----------------------------------------------------------------

	int lgcEvaluatorSolve(LGCEvaluator ev, int *outOk, double **outSolution, int *outLen)
	{
		try
		{
			Eigen::VectorXd solution;
			bool ok = EV(ev).tryLGCSolve(solution);
			*outOk = ok ? 1 : 0;
			eigenVecToArray(solution, outSolution, outLen);
			return 0;
		}
		CATCH_ERR
	}

	// --- Covariances -----------------------------------------------------------

	int lgcEvaluatorGetCovarianceBlock(LGCEvaluator ev, const int *unknowns, int len, double **outData, int *outRows, int *outCols)
	{
		try
		{
			const std::vector<int> indices(unknowns, unknowns + len);
			return denseToArray(EV(ev).getCovarianceBlock(indices), outData, outRows, outCols);
		}
		CATCH_ERR
	}

	int lgcEvaluatorPropagateCovariance(LGCEvaluator ev, const int *rows, const int *cols, const double *vals, int nnz, int nrows, int ncols, double **outData, int *outRows, int *outCols)
	{
		try
		{
			std::vector<Eigen::Triplet<double>> triplets;
			triplets.reserve(nnz);
			for (int k = 0; k < nnz; ++k)
			{
				if (rows[k] < 0 || rows[k] >= nrows || cols[k] < 0 || cols[k] >= ncols)
					throw std::out_of_range("Entry (" + std::to_string(rows[k]) + ", " + std::to_string(cols[k]) + ") outside the " + std::to_string(nrows) + " x "
						+ std::to_string(ncols) + " matrix");
				triplets.emplace_back(rows[k], cols[k], vals[k]);
			}
			TSparseMatrix J(nrows, ncols);
			J.setFromTriplets(triplets.begin(), triplets.end());
			return denseToArray(EV(ev).propagateCovariance(J), outData, outRows, outCols);
		}
		CATCH_ERR
	}

	int lgcEvaluatorPropagateCovarianceBlocks(LGCEvaluator ev, const int *rows, const int *cols, const double *vals, int nnz, int nrows, int ncols, int blockSize, double **outData, int *outBlocks)
	{
		try
		{
			std::vector<Eigen::Triplet<double>> triplets;
			triplets.reserve(nnz);
			for (int k = 0; k < nnz; ++k)
			{
				if (rows[k] < 0 || rows[k] >= nrows || cols[k] < 0 || cols[k] >= ncols)
					throw std::out_of_range("Entry (" + std::to_string(rows[k]) + ", " + std::to_string(cols[k]) + ") outside the " + std::to_string(nrows) + " x "
						+ std::to_string(ncols) + " matrix");
				triplets.emplace_back(rows[k], cols[k], vals[k]);
			}
			TSparseMatrix J(nrows, ncols);
			J.setFromTriplets(triplets.begin(), triplets.end());
			*outData = blocksToArray(EV(ev).propagateCovarianceBlocks(J, blockSize), blockSize);
			*outBlocks = nrows / blockSize;
			return 0;
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetPointCovariance(LGCEvaluator ev, const char *point, const char *frame, double **outData, int *outRows, int *outCols)
	{
		try
		{
			return denseToArray(EV(ev).getPointCovariance(point, frame), outData, outRows, outCols);
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetRelativeCovariance(LGCEvaluator ev, const char *point1, const char *point2, const char *frame, double **outData, int *outRows, int *outCols)
	{
		try
		{
			return denseToArray(EV(ev).getRelativeCovariance(point1, point2, frame), outData, outRows, outCols);
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetRelativeCovariances(LGCEvaluator ev, const char *const *points1, const char *const *points2, int nPairs, const char *const *frames, int nFrames, double **outData)
	{
		try
		{
			*outData = blocksToArray(EV(ev).getRelativeCovariances(toPairs(points1, points2, nPairs), std::vector<std::string>(frames, frames + nFrames)), 3);
			return 0;
		}
		CATCH_ERR
	}

	// --- Coordinates in a frame ------------------------------------------------

	int lgcEvaluatorGetPointEstimate(LGCEvaluator ev, const char *point, const char *frame, double **outData, int *outLen)
	{
		try
		{
			eigenVecToArray(EV(ev).getPointEstimate(point, frame), outData, outLen);
			return 0;
		}
		CATCH_ERR
	}

	int lgcEvaluatorGetRelativeEstimates(LGCEvaluator ev, const char *const *points1, const char *const *points2, int nPairs, const char *const *frames, int nFrames, double **outData)
	{
		try
		{
			int rows = 0, cols = 0;
			return denseToArray(EV(ev).getRelativeEstimates(toPairs(points1, points2, nPairs), std::vector<std::string>(frames, frames + nFrames)), outData, &rows, &cols);
		}
		CATCH_ERR
	}

	// --- Obs index mapping -----------------------------------------------------

	int lgcEvaluatorGetObsIndexToLineNumber(LGCEvaluator ev, int **outKeys, int **outValues, int *outLen)
	{
		try
		{
			const auto &mapping = EV(ev).getObsIndexToLineNumber();
			*outLen = static_cast<int>(mapping.size());
			std::unique_ptr<int[]> keys(new int[*outLen]);
			std::unique_ptr<int[]> values(new int[*outLen]);
			int i = 0;
			for (const auto &kv : mapping)
			{
				keys[i] = kv.first;
				values[i] = kv.second;
				++i;
			}
			*outKeys = keys.release();
			*outValues = values.release();
			return 0;
		}
		CATCH_ERR
	}

	// --- Adjustable-object access (points & frames) ---------------------------

	LGCAdjObj lgcEvaluatorGetPoint(LGCEvaluator ev, const char *name)
	{
		try
		{
			const std::string sname(name);
			if (!EV(ev).getData().getPoints().doesObjectExist(sname))
			{
				lastError = "Point " + sname + " not found";
				return nullptr;
			}
			return const_cast<LGCAdjustablePoint *>(&EV(ev).getData().getPoints().getObject(sname));
		}
		CATCH_NULL
	}

	LGCAdjObj lgcEvaluatorGetFrame(LGCEvaluator ev, const char *name)
	{
		try
		{
			auto iter = EV(ev).getData().locateNode(std::string(name));
			return &(iter.node->data.get()->frame);
		}
		CATCH_NULL
	}

	const char *lgcAdjObjGetName(LGCAdjObj obj)
	{
		return ADJ(obj).getName().c_str();
	}

	int lgcAdjObjGetFirstUidx(LGCAdjObj obj)
	{
		try
		{
			return ADJ(obj).getFirstUidx();
		}
		CATCH_ERR
	}

	int lgcAdjObjGetRelativeUnknIndices(LGCAdjObj obj, int **outData, int *outLen)
	{
		try
		{
			auto indices = ADJ(obj).getRelativeUnknIndices();
			*outLen = static_cast<int>(indices.size());
			*outData = new int[*outLen];
			std::copy(indices.begin(), indices.end(), *outData);
			return 0;
		}
		CATCH_ERR
	}

	int lgcAdjObjGetEstVector(LGCAdjObj obj, double **outData, int *outLen)
	{
		try
		{
			eigenVecToArray(ADJ(obj).getEstVector(), outData, outLen);
			return 0;
		}
		CATCH_ERR
	}

} // extern "C"
