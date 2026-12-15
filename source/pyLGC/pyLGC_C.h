// SPDX-FileCopyrightText: CERN
//
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef PYLGC_C_H
#define PYLGC_C_H

#ifdef _WIN32
#	ifdef PYLGC_C_EXPORTS
#		define PYLGC_API __declspec(dllexport)
#	else
#		define PYLGC_API __declspec(dllimport)
#	endif
#else
#	define PYLGC_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C"
{
#endif

	typedef void *LGCEvaluator;
	typedef void *LGCAdjObj;

	/* Error handling — returns message from last failed call (thread-local). */
	PYLGC_API const char *lgcGetLastError(void);

	/* Returns the LGC2 library version string, e.g. "vMAJOR.MINOR.PATCH". */
	PYLGC_API const char *lgcGetLGCVersion(void);

	/* Memory management — caller must free arrays returned by the API. */
	PYLGC_API void lgcFreeDoubleArray(double *ptr);
	PYLGC_API void lgcFreeIntArray(int *ptr);

	/* Evaluator lifecycle */
	PYLGC_API LGCEvaluator lgcEvaluatorCreate(const char *filePath);
	PYLGC_API void lgcEvaluatorDestroy(LGCEvaluator ev);

	/* Evaluation & parameters — return 0 on success, -1 on error.
	   lgcEvaluatorEvaluate returns 1=true, 0=false, -1=error. */
	PYLGC_API int lgcEvaluatorEvaluate(LGCEvaluator ev);
	PYLGC_API int lgcEvaluatorSetParameters(LGCEvaluator ev, const double *data, int len);
	PYLGC_API int lgcEvaluatorGetEstimatedParameters(LGCEvaluator ev, double **outData, int *outLen);

	/* Indices (UEOIndices) */
	PYLGC_API int lgcEvaluatorGetProblemDimensions(LGCEvaluator ev, int *u, int *e, int *o, int *c);

	/* Vectors */
	PYLGC_API int lgcEvaluatorGetMisclosure(LGCEvaluator ev, double **outData, int *outLen);
	PYLGC_API int lgcEvaluatorGetConstraintMisclosure(LGCEvaluator ev, double **outData, int *outLen);

	/* Observation vector L of the misclosure W = F(x) - L (radians, metres); getting it requires a preceding evaluation. A point with sigma
	   contributes its observed coordinates (rotated by its angles), equal to the provisional ones for the input as read. A RADI contributes
	   the observed offset of its point from the line, 0 unless given. Setting requires a new evaluation and invalidates the covariances. */
	PYLGC_API int lgcEvaluatorGetObservations(LGCEvaluator ev, double **outData, int *outLen);
	PYLGC_API int lgcEvaluatorSetObservations(LGCEvaluator ev, const double *data, int len);
	/* Calculated measurements F(x) at the evaluated parameters (radians, metres), an angle on the branch of its observation.
	   Requires a preceding evaluation. */
	PYLGC_API int lgcEvaluatorGetCalcMeas(LGCEvaluator ev, double **outData, int *outLen);

	/* Sparse matrices as COO triplets (rows, cols, vals arrays of length nnz) */
	PYLGC_API int lgcEvaluatorGetFirstDesignMatrix(LGCEvaluator ev, int **outRows, int **outCols, double **outVals, int *outNnz, int *outNrows, int *outNcols);
	PYLGC_API int lgcEvaluatorGetSecondDesignMatrix(LGCEvaluator ev, int **outRows, int **outCols, double **outVals, int *outNnz, int *outNrows, int *outNcols);
	PYLGC_API int lgcEvaluatorGetConstraintDesignMatrix(LGCEvaluator ev, int **outRows, int **outCols, double **outVals, int *outNnz, int *outNrows, int *outNcols);
	PYLGC_API int lgcEvaluatorGetWeightMatrix(LGCEvaluator ev, int **outRows, int **outCols, double **outVals, int *outNnz, int *outNrows, int *outNcols);

	/* Solve — returns 0 on success (-1 on error); outOk is 1 if solve converged.
	   The getters of the evaluation then require a new lgcEvaluatorEvaluate. */
	PYLGC_API int lgcEvaluatorSolve(LGCEvaluator ev, int *outOk, double **outSolution, int *outLen);

	/* Covariances of the last successful solve, unknowns in the order of the parameter vector. Dense matrices are returned
	   row-major (outRows x outCols). They fail before a successful solve and after lgcEvaluatorSetParameters. */
	PYLGC_API int lgcEvaluatorGetCovarianceBlock(LGCEvaluator ev, const int *unknowns, int len, double **outData, int *outRows, int *outCols);
	/* J * Qxx * J^T, J given as COO triplets (nrows x ncols, ncols = number of unknowns) */
	PYLGC_API int
		lgcEvaluatorPropagateCovariance(LGCEvaluator ev, const int *rows, const int *cols, const double *vals, int nnz, int nrows, int ncols, double **outData, int *outRows, int *outCols);
	/* Diagonal blocks of J * Qxx * J^T, one blockSize x blockSize block for every blockSize consecutive rows of J, row-major one
	   after the other in outData (outBlocks x blockSize x blockSize) */
	PYLGC_API int
		lgcEvaluatorPropagateCovarianceBlocks(LGCEvaluator ev, const int *rows, const int *cols, const double *vals, int nnz, int nrows, int ncols, int blockSize, double **outData, int *outBlocks);
	/* 3 x 3 covariance of the point coordinates expressed in frame */
	PYLGC_API int lgcEvaluatorGetPointCovariance(LGCEvaluator ev, const char *point, const char *frame, double **outData, int *outRows, int *outCols);
	/* 3 x 3 covariance of the coordinate difference point2 - point1 expressed in frame */
	PYLGC_API int lgcEvaluatorGetRelativeCovariance(LGCEvaluator ev, const char *point1, const char *point2, const char *frame, double **outData, int *outRows, int *outCols);
	/* 3 x 3 covariances of the coordinate differences points2[i] - points1[i], computed together and returned row-major one after the
	   other in outData (nPairs x 3 x 3). frames holds the frame the differences are expressed in: one for all pairs (nFrames = 1) or
	   one per pair (nFrames = nPairs). */
	PYLGC_API int
		lgcEvaluatorGetRelativeCovariances(LGCEvaluator ev, const char *const *points1, const char *const *points2, int nPairs, const char *const *frames, int nFrames, double **outData);

	/* Coordinates of a point expressed in frame, at the current parameters (3 values) */
	PYLGC_API int lgcEvaluatorGetPointEstimate(LGCEvaluator ev, const char *point, const char *frame, double **outData, int *outLen);
	/* Coordinate differences points2[i] - points1[i] at the current parameters, row-major one after the other in outData (nPairs x 3).
	   frames as for lgcEvaluatorGetRelativeCovariances. */
	PYLGC_API int
		lgcEvaluatorGetRelativeEstimates(LGCEvaluator ev, const char *const *points1, const char *const *points2, int nPairs, const char *const *frames, int nFrames, double **outData);

	/* Obs-index-to-line-number mapping (parallel key/value arrays) */
	PYLGC_API int lgcEvaluatorGetObsIndexToLineNumber(LGCEvaluator ev, int **outKeys, int **outValues, int *outLen);

	/* Adjustable-object access (points & frames) — returns NULL on error
	   (check lgcGetLastError). Returned handle is borrowed (valid as long as the
	   evaluator lives). */
	PYLGC_API LGCAdjObj lgcEvaluatorGetPoint(LGCEvaluator ev, const char *name);
	PYLGC_API LGCAdjObj lgcEvaluatorGetFrame(LGCEvaluator ev, const char *name);
	PYLGC_API const char *lgcAdjObjGetName(LGCAdjObj obj);
	/* Index of the first unknown of the object, -1 on error: an object without unknowns has none */
	PYLGC_API int lgcAdjObjGetFirstUidx(LGCAdjObj obj);
	PYLGC_API int lgcAdjObjGetRelativeUnknIndices(LGCAdjObj obj, int **outData, int *outLen);
	PYLGC_API int lgcAdjObjGetEstVector(LGCAdjObj obj, double **outData, int *outLen);

#ifdef __cplusplus
}
#endif

#endif /* PYLGC_C_H */
