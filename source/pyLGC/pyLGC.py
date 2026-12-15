# SPDX-FileCopyrightText: CERN
#
# SPDX-License-Identifier: GPL-3.0-or-later

"""Python bindings for LGC2 (ctypes wrapper around pyLGC_C)."""

import ctypes
import os
import sys
from collections import namedtuple

import numpy as np

# ---------------------------------------------------------------------------
# Load the shared library
# ---------------------------------------------------------------------------

# NOTE: only Windows and Linux are officially supported. macOS has never
# been tested; if pyLGC_C is ever built on macOS (producing a .dylib), add
# a fallback for that here.
_dll_name = "pyLGC_C.dll" if sys.platform == "win32" else "libpyLGC_C.so"
_dll_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), _dll_name)
_lib = ctypes.CDLL(_dll_path)

# ---------------------------------------------------------------------------
# ctypes shorthand
# ---------------------------------------------------------------------------

_vp = ctypes.c_void_p
_cp = ctypes.c_char_p
_ip = ctypes.POINTER(ctypes.c_int)
_dp = ctypes.POINTER(ctypes.c_double)
_ipp = ctypes.POINTER(_ip)
_dpp = ctypes.POINTER(_dp)
_cpp = ctypes.POINTER(_cp)
_int = ctypes.c_int
_dbl = ctypes.c_double

# ---------------------------------------------------------------------------
# Declare C function signatures
# ---------------------------------------------------------------------------


def _sig(name, restype, argtypes):
    fn = getattr(_lib, name)
    fn.restype = restype
    fn.argtypes = argtypes
    return fn


_get_last_error = _sig("lgcGetLastError", _cp, [])
_get_version = _sig("lgcGetLGCVersion", _cp, [])
_free_double = _sig("lgcFreeDoubleArray", None, [_dp])
_free_int = _sig("lgcFreeIntArray", None, [_ip])

_ev_create = _sig("lgcEvaluatorCreate", _vp, [_cp])
_ev_destroy = _sig("lgcEvaluatorDestroy", None, [_vp])
_ev_evaluate = _sig("lgcEvaluatorEvaluate", _int, [_vp])
_ev_set_params = _sig("lgcEvaluatorSetParameters", _int, [_vp, _dp, _int])
_ev_get_params = _sig("lgcEvaluatorGetEstimatedParameters", _int, [_vp, _dpp, _ip])
_ev_get_indices = _sig(
    "lgcEvaluatorGetProblemDimensions", _int, [_vp, _ip, _ip, _ip, _ip]
)
_ev_get_misc = _sig("lgcEvaluatorGetMisclosure", _int, [_vp, _dpp, _ip])
_ev_get_cmisc = _sig("lgcEvaluatorGetConstraintMisclosure", _int, [_vp, _dpp, _ip])
_ev_get_obs = _sig("lgcEvaluatorGetObservations", _int, [_vp, _dpp, _ip])
_ev_set_obs = _sig("lgcEvaluatorSetObservations", _int, [_vp, _dp, _int])
_ev_get_calc = _sig("lgcEvaluatorGetCalcMeas", _int, [_vp, _dpp, _ip])
_ev_get_A = _sig(
    "lgcEvaluatorGetFirstDesignMatrix", _int, [_vp, _ipp, _ipp, _dpp, _ip, _ip, _ip]
)
_ev_get_B = _sig(
    "lgcEvaluatorGetSecondDesignMatrix", _int, [_vp, _ipp, _ipp, _dpp, _ip, _ip, _ip]
)
_ev_get_A2 = _sig(
    "lgcEvaluatorGetConstraintDesignMatrix",
    _int,
    [_vp, _ipp, _ipp, _dpp, _ip, _ip, _ip],
)
_ev_get_P = _sig(
    "lgcEvaluatorGetWeightMatrix", _int, [_vp, _ipp, _ipp, _dpp, _ip, _ip, _ip]
)
_ev_solve = _sig("lgcEvaluatorSolve", _int, [_vp, _ip, _dpp, _ip])
_ev_obs_map = _sig("lgcEvaluatorGetObsIndexToLineNumber", _int, [_vp, _ipp, _ipp, _ip])
_ev_cov_block = _sig(
    "lgcEvaluatorGetCovarianceBlock", _int, [_vp, _ip, _int, _dpp, _ip, _ip]
)
_ev_cov_propagate = _sig(
    "lgcEvaluatorPropagateCovariance",
    _int,
    [_vp, _ip, _ip, _dp, _int, _int, _int, _dpp, _ip, _ip],
)
_ev_cov_propagate_blocks = _sig(
    "lgcEvaluatorPropagateCovarianceBlocks",
    _int,
    [_vp, _ip, _ip, _dp, _int, _int, _int, _int, _dpp, _ip],
)
_ev_cov_point = _sig(
    "lgcEvaluatorGetPointCovariance", _int, [_vp, _cp, _cp, _dpp, _ip, _ip]
)
_ev_cov_relative = _sig(
    "lgcEvaluatorGetRelativeCovariance", _int, [_vp, _cp, _cp, _cp, _dpp, _ip, _ip]
)
_ev_cov_relative_many = _sig(
    "lgcEvaluatorGetRelativeCovariances",
    _int,
    [_vp, _cpp, _cpp, _int, _cpp, _int, _dpp],
)
_ev_point_estimate = _sig(
    "lgcEvaluatorGetPointEstimate", _int, [_vp, _cp, _cp, _dpp, _ip]
)
_ev_relative_estimates = _sig(
    "lgcEvaluatorGetRelativeEstimates",
    _int,
    [_vp, _cpp, _cpp, _int, _cpp, _int, _dpp],
)

_ev_get_point = _sig("lgcEvaluatorGetPoint", _vp, [_vp, _cp])
_ev_get_frame = _sig("lgcEvaluatorGetFrame", _vp, [_vp, _cp])
_adj_get_name = _sig("lgcAdjObjGetName", _cp, [_vp])
_adj_get_uidx = _sig("lgcAdjObjGetFirstUidx", _int, [_vp])
_adj_get_rel = _sig("lgcAdjObjGetRelativeUnknIndices", _int, [_vp, _ipp, _ip])
_adj_get_est = _sig("lgcAdjObjGetEstVector", _int, [_vp, _dpp, _ip])

# ---------------------------------------------------------------------------
# Error helpers
# ---------------------------------------------------------------------------


def _last_error():
    msg = _get_last_error()
    return msg.decode("utf-8") if msg else "Unknown error"


def getLGCVersion():
    """Return the LGC2 library version string, e.g. "vMAJOR.MINOR.PATCH"."""
    return _get_version().decode("utf-8")


def _check(result):
    if result == -1:
        raise RuntimeError(_last_error())
    return result


def _check_ptr(ptr):
    if not ptr:
        raise RuntimeError(_last_error())
    return ptr


# ---------------------------------------------------------------------------
# Array extraction helpers
# ---------------------------------------------------------------------------


def _doubles(func, *args):
    data = _dp()
    n = _int()
    _check(func(*args, ctypes.byref(data), ctypes.byref(n)))
    try:
        out = np.ctypeslib.as_array(data, shape=(n.value,)).copy()
    finally:
        _free_double(data)
    return out


def _ints(func, *args):
    data = _ip()
    n = _int()
    _check(func(*args, ctypes.byref(data), ctypes.byref(n)))
    try:
        out = np.ctypeslib.as_array(data, shape=(n.value,)).copy()
    finally:
        _free_int(data)
    return out


def _dense(func, *args):
    data = _dp()
    nrows = _int()
    ncols = _int()
    _check(func(*args, ctypes.byref(data), ctypes.byref(nrows), ctypes.byref(ncols)))
    try:
        out = np.ctypeslib.as_array(data, shape=(nrows.value * ncols.value,)).copy()
    finally:
        _free_double(data)
    return out.reshape(nrows.value, ncols.value)


def _int_array(values):
    return np.ascontiguousarray(values, dtype=np.intc).ravel()


def _triplets(J):
    """COO triplets and shape of J, given as scipy sparse matrix, as tuple
    (rows, cols, vals, nrows, ncols) or as dense array."""
    if hasattr(J, "tocoo"):
        coo = J.tocoo()
        rows, cols, vals = coo.row, coo.col, coo.data
        nrows, ncols = coo.shape
    elif isinstance(J, tuple):
        rows, cols, vals, nrows, ncols = J
    else:
        dense = np.atleast_2d(np.asarray(J, dtype=np.float64))
        rows, cols = np.nonzero(dense)
        vals = dense[rows, cols]
        nrows, ncols = dense.shape
    vals = np.ascontiguousarray(vals, dtype=np.float64).ravel()
    return _int_array(rows), _int_array(cols), vals, int(nrows), int(ncols)


def _blocks(data, count, size):
    """Copy of count square blocks of one size from a C array, which is freed."""
    try:
        out = np.ctypeslib.as_array(data, shape=(count * size * size,)).copy()
    finally:
        _free_double(data)
    return out.reshape(count, size, size)


def _pair_arguments(pairs, frame):
    """C arguments for a list of point pairs and their frames. An entry is
    (point1, point2) or (point1, point2, frame); entries without a frame use
    the argument frame: one name for all of them, or a list with one name per
    entry when no entry names a frame."""
    if any(len(entry) == 3 for entry in pairs):
        if not isinstance(frame, str):
            raise ValueError("Frames are given in the entries and as a list.")
        frames = [entry[2] if len(entry) == 3 else frame for entry in pairs]
    else:
        frames = [frame] if isinstance(frame, str) else list(frame)
    first = (_cp * len(pairs))(*[entry[0].encode("utf-8") for entry in pairs])
    second = (_cp * len(pairs))(*[entry[1].encode("utf-8") for entry in pairs])
    names = (_cp * len(frames))(*[name.encode("utf-8") for name in frames])
    return first, second, len(pairs), names, len(frames)


def _sparse(func, *args):
    rows = _ip()
    cols = _ip()
    vals = _dp()
    nnz = _int()
    nrows = _int()
    ncols = _int()
    _check(
        func(
            *args,
            ctypes.byref(rows),
            ctypes.byref(cols),
            ctypes.byref(vals),
            ctypes.byref(nnz),
            ctypes.byref(nrows),
            ctypes.byref(ncols),
        )
    )
    try:
        k = nnz.value
        r = np.ctypeslib.as_array(rows, shape=(k,)).copy()
        c = np.ctypeslib.as_array(cols, shape=(k,)).copy()
        v = np.ctypeslib.as_array(vals, shape=(k,)).copy()
    finally:
        _free_int(rows)
        _free_int(cols)
        _free_double(vals)
    return (r, c, v, nrows.value, ncols.value)


# ---------------------------------------------------------------------------
# Public types
# ---------------------------------------------------------------------------

UEOIndices = namedtuple("UEOIndices", ["UIndex", "EIndex", "OIndex", "CIndex"])


class AdjustableObject:
    """Borrowed reference to an adjustable object (lifetime tied to Evaluator).
    Works for both points and frames."""

    def __init__(self, handle):
        self._h = handle

    def getName(self):
        return _adj_get_name(self._h).decode("utf-8")

    def getFirstUidx(self):
        return _check(_adj_get_uidx(self._h))

    def getRelativeUnknIndices(self):
        return _ints(_adj_get_rel, self._h)

    def getEstVector(self):
        return _doubles(_adj_get_est, self._h)


# Backwards-compatible aliases
AdjustablePoint = AdjustableObject
AdjustableFrame = AdjustableObject


class Evaluator:
    """Main LGC least-squares evaluator."""

    def __init__(self, filePath):
        self._h = _check_ptr(_ev_create(filePath.encode("utf-8")))

    def __del__(self, _destroy=_ev_destroy):
        if getattr(self, "_h", None):
            _destroy(self._h)
            self._h = None

    def evaluate(self):
        r = _ev_evaluate(self._h)
        if r == -1:
            raise RuntimeError(_last_error())
        return bool(r)

    def setParameters(self, para):
        arr = (ctypes.c_double * len(para))(*para)
        _check(_ev_set_params(self._h, arr, len(para)))

    def getEstimatedParameters(self):
        return _doubles(_ev_get_params, self._h)

    def getProblemDimensions(self):
        u, e, o, c = _int(), _int(), _int(), _int()
        _check(
            _ev_get_indices(
                self._h,
                ctypes.byref(u),
                ctypes.byref(e),
                ctypes.byref(o),
                ctypes.byref(c),
            )
        )
        return UEOIndices(u.value, e.value, o.value, c.value)

    def getMisclosure(self):
        return _doubles(_ev_get_misc, self._h)

    def getConstraintMisclosure(self):
        return _doubles(_ev_get_cmisc, self._h)

    def getObservations(self):
        return _doubles(_ev_get_obs, self._h)

    def setObservations(self, obs):
        arr = np.ascontiguousarray(obs, dtype=np.float64).ravel()
        _check(_ev_set_obs(self._h, arr.ctypes.data_as(_dp), len(arr)))

    def getCalcMeas(self):
        return _doubles(_ev_get_calc, self._h)

    def getFirstDesignMatrix(self):
        return _sparse(_ev_get_A, self._h)

    def getSecondDesignMatrix(self):
        return _sparse(_ev_get_B, self._h)

    def getConstraintDesignMatrix(self):
        return _sparse(_ev_get_A2, self._h)

    def getWeightMatrix(self):
        return _sparse(_ev_get_P, self._h)

    def solve(self):
        ok = _int()
        sol = _dp()
        n = _int()
        _check(_ev_solve(self._h, ctypes.byref(ok), ctypes.byref(sol), ctypes.byref(n)))
        try:
            solution = np.ctypeslib.as_array(sol, shape=(n.value,)).copy()
        finally:
            _free_double(sol)
        return (bool(ok.value), solution)

    def getCovarianceBlock(self, unknowns):
        idx = _int_array(unknowns)
        return _dense(_ev_cov_block, self._h, idx.ctypes.data_as(_ip), len(idx))

    def propagateCovariance(self, J):
        rows, cols, vals, nrows, ncols = _triplets(J)
        return _dense(
            _ev_cov_propagate,
            self._h,
            rows.ctypes.data_as(_ip),
            cols.ctypes.data_as(_ip),
            vals.ctypes.data_as(_dp),
            len(vals),
            nrows,
            ncols,
        )

    def propagateCovarianceBlocks(self, J, blockSize):
        rows, cols, vals, nrows, ncols = _triplets(J)
        data = _dp()
        count = _int()
        _check(
            _ev_cov_propagate_blocks(
                self._h,
                rows.ctypes.data_as(_ip),
                cols.ctypes.data_as(_ip),
                vals.ctypes.data_as(_dp),
                len(vals),
                nrows,
                ncols,
                int(blockSize),
                ctypes.byref(data),
                ctypes.byref(count),
            )
        )
        return _blocks(data, count.value, int(blockSize))

    def getPointCovariance(self, point, frame="ROOT"):
        return _dense(
            _ev_cov_point, self._h, point.encode("utf-8"), frame.encode("utf-8")
        )

    def getRelativeCovariance(self, point1, point2, frame="ROOT"):
        return _dense(
            _ev_cov_relative,
            self._h,
            point1.encode("utf-8"),
            point2.encode("utf-8"),
            frame.encode("utf-8"),
        )

    def getRelativeCovariances(self, pairs, frame="ROOT"):
        data = _dp()
        _check(
            _ev_cov_relative_many(
                self._h, *_pair_arguments(pairs, frame), ctypes.byref(data)
            )
        )
        return _blocks(data, len(pairs), 3)

    def getPointEstimate(self, point, frame="ROOT"):
        return _doubles(
            _ev_point_estimate, self._h, point.encode("utf-8"), frame.encode("utf-8")
        )

    def getRelativeEstimate(self, point1, point2, frame="ROOT"):
        return self.getRelativeEstimates([(point1, point2)], frame)[0]

    def getRelativeEstimates(self, pairs, frame="ROOT"):
        data = _dp()
        _check(
            _ev_relative_estimates(
                self._h, *_pair_arguments(pairs, frame), ctypes.byref(data)
            )
        )
        try:
            out = np.ctypeslib.as_array(data, shape=(3 * len(pairs),)).copy()
        finally:
            _free_double(data)
        return out.reshape(len(pairs), 3)

    def getObsIndexToLineNumber(self):
        keys = _ip()
        vals = _ip()
        n = _int()
        _check(
            _ev_obs_map(
                self._h, ctypes.byref(keys), ctypes.byref(vals), ctypes.byref(n)
            )
        )
        try:
            result = {keys[i]: vals[i] for i in range(n.value)}
        finally:
            _free_int(keys)
            _free_int(vals)
        return result

    def getPoint(self, name):
        h = _check_ptr(_ev_get_point(self._h, name.encode("utf-8")))
        return AdjustableObject(h)

    def getFrame(self, name):
        h = _check_ptr(_ev_get_frame(self._h, name.encode("utf-8")))
        return AdjustableObject(h)
