"""Test suite for pyLGC bindings."""

import re

import numpy as np
from numpy.linalg import norm
import pytest
import pyLGC

LGC_FILE = "Title-Example.lgc2"
BROKEN_FILE = "Title-Example_broken.lgc2"
CHAIN_FILE = "Levelling-Chain.lgc2"


@pytest.fixture
def ev():
    return pyLGC.Evaluator(LGC_FILE)


# --- Version ---


def test_get_version():
    version = pyLGC.getLGCVersion()
    assert re.fullmatch(r"v\d+\.\d+\..+", version), (
        f"Unexpected version format: {version!r}"
    )

    # Regression: these must NOT match (previously the loose startswith/count(".") check let them through).
    for invalid in ("v.a.b", "v1..2", "v2.1a.0", "v2.1.", "vA.1.0", "v2a.1.0"):
        assert not re.fullmatch(r"v\d+\.\d+\..+", invalid), (
            f"Regex should reject {invalid!r}"
        )


# --- Loading ---


def test_load_dimensions(ev):
    idx = ev.getProblemDimensions()
    assert idx.UIndex > 0
    assert idx.EIndex > 0
    assert idx.OIndex > 0


def test_get_params_before_evaluate(ev):
    """getEstimatedParameters returns provisional values without needing evaluate()."""
    params = ev.getEstimatedParameters()
    assert len(params) == ev.getProblemDimensions().UIndex
    assert norm(params) > 0  # provisionals should be non-zero


def test_load_broken_file():
    with pytest.raises(RuntimeError, match="Errors found"):
        pyLGC.Evaluator(BROKEN_FILE)


def test_load_nonexistent_file():
    with pytest.raises(RuntimeError, match="Cannot open"):
        pyLGC.Evaluator("does_not_exist.lgc2")


# --- Parameter set/get ---


def test_set_get_round_trip(ev):
    ev.evaluate()
    params = ev.getEstimatedParameters()
    params[0] += 42.0
    ev.setParameters(params)
    assert abs(ev.getEstimatedParameters()[0] - params[0]) < 1e-10


def test_set_get_restore(ev):
    ev.evaluate()
    original = ev.getEstimatedParameters()
    ev.setParameters(original + 1.0)
    ev.setParameters(original)
    assert norm(original - ev.getEstimatedParameters(), np.inf) < 1e-10


def test_set_wrong_dimension(ev):
    with pytest.raises(RuntimeError, match="wrong dimension"):
        ev.setParameters([1.0, 2.0, 3.0])


def test_random_set_get_round_trip(ev):
    rng = np.random.default_rng(42)
    n = ev.getProblemDimensions().UIndex
    for _ in range(20):
        params_in = rng.uniform(-np.pi, np.pi, size=n)
        ev.setParameters(params_in)
        assert norm(params_in - ev.getEstimatedParameters(), np.inf) < 1e-10


# --- Evaluate ---


def test_evaluate_without_set_uses_provisionals(ev):
    ev.evaluate()
    w = ev.getMisclosure()
    A = ev.getFirstDesignMatrix()
    assert len(w) > 0
    assert len(A[2]) > 0


def test_evaluate_changes_misclosure(ev):
    ev.evaluate()
    w_before = ev.getMisclosure()
    params = ev.getEstimatedParameters()
    params[0] += 1.0
    ev.setParameters(params)
    ev.evaluate()
    assert norm(w_before - ev.getMisclosure(), np.inf) > 1e-15


def test_evaluate_is_idempotent(ev):
    ev.evaluate()
    w1 = ev.getMisclosure()
    ev.evaluate()
    assert norm(w1 - ev.getMisclosure()) == 0.0


def test_multiple_set_evaluate_cycles(ev):
    n = ev.getProblemDimensions().UIndex
    for i in range(5):
        ev.setParameters([float(i) * 0.001] * n)
        ev.evaluate()
        ev.getMisclosure()


# --- Getters without evaluate raise ---


@pytest.mark.parametrize(
    "getter",
    [
        "getMisclosure",
        "getFirstDesignMatrix",
        "getSecondDesignMatrix",
        "getWeightMatrix",
        "getConstraintDesignMatrix",
        "getConstraintMisclosure",
    ],
)
def test_getter_without_evaluate_raises(ev, getter):
    with pytest.raises(RuntimeError, match="evaluate"):
        getattr(ev, getter)()


@pytest.mark.parametrize("getter", ["getMisclosure", "getFirstDesignMatrix"])
def test_getter_after_set_without_evaluate_raises(ev, getter):
    ev.setParameters([0.0] * ev.getProblemDimensions().UIndex)
    with pytest.raises(RuntimeError, match="evaluate"):
        getattr(ev, getter)()


# --- Matrix/vector shapes ---


def test_matrix_shapes(ev):
    ev.evaluate()
    idx = ev.getProblemDimensions()

    A = ev.getFirstDesignMatrix()
    assert (A[3], A[4]) == (idx.EIndex, idx.UIndex)
    assert len(A[2]) > 0

    B = ev.getSecondDesignMatrix()
    assert (B[3], B[4]) == (idx.EIndex, idx.OIndex)
    assert len(B[2]) > 0

    P = ev.getWeightMatrix()
    assert (P[3], P[4]) == (idx.OIndex, idx.OIndex)
    assert len(P[2]) > 0

    A2 = ev.getConstraintDesignMatrix()
    assert (A2[3], A2[4]) == (idx.CIndex, idx.UIndex)


def test_vector_lengths(ev):
    ev.evaluate()
    idx = ev.getProblemDimensions()
    assert len(ev.getMisclosure()) == idx.EIndex
    assert len(ev.getConstraintMisclosure()) == idx.CIndex


# --- Point and frame lookup ---


def test_point_lookup(ev):
    pt = ev.getPoint("H4.XBPF.22716.E")
    assert pt.getName() == "H4.XBPF.22716.E"
    assert len(pt.getRelativeUnknIndices()) == 3
    assert pt.getFirstUidx() >= 0


def test_frame_lookup(ev):
    frame = ev.getFrame("testFrame")
    assert frame.getName() == "testFrame"
    assert len(frame.getRelativeUnknIndices()) == 4
    assert frame.getFirstUidx() >= 0


def test_root_frame_is_fixed(ev):
    root = ev.getFrame("ROOT")
    assert len(root.getRelativeUnknIndices()) == 0


def test_invalid_point_raises(ev):
    with pytest.raises(RuntimeError, match="not found"):
        ev.getPoint("DOES_NOT_EXIST")


def test_invalid_frame_raises(ev):
    with pytest.raises(RuntimeError, match="not found"):
        ev.getFrame("DOES_NOT_EXIST")


# --- Obs index mapping ---


def test_obs_index_to_line_number(ev):
    mapping = ev.getObsIndexToLineNumber()
    assert len(mapping) > 0


def test_obs_line_numbers_monotonic(ev):
    """Consecutive obs indices map to non-decreasing line numbers.

    This holds for Title-Example.lgc2 where observations appear in order;
    it may not hold for all input files in general.
    """
    mapping = ev.getObsIndexToLineNumber()
    keys = sorted(mapping.keys())
    for i in range(len(keys) - 1):
        line_curr = mapping[keys[i]]
        line_next = mapping[keys[i + 1]]
        assert line_next >= line_curr


# --- solve ---


def test_solve(ev):
    ok, solution = ev.solve()
    assert ok
    assert len(solution) == ev.getProblemDimensions().UIndex


def test_getter_after_solve_requires_evaluate(ev):
    ev.solve()
    with pytest.raises(RuntimeError, match="evaluate"):
        ev.getFirstDesignMatrix()
    ev.evaluate()
    A = ev.getFirstDesignMatrix()
    assert len(A[2]) > 0


SOLVE_INPUT = """*TITR
A fixed at height 0, B with the provisional height 0, DVER A B = Z(B) - Z(A) = 1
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
"""


def test_evaluate_after_solve_is_at_the_solution(tmp_path):
    path = tmp_path / "solve.lgc2"
    path.write_text(SOLVE_INPUT)
    ev = pyLGC.Evaluator(str(path))
    ev.evaluate()
    # W = F(x) - L = 0 - 1 at the provisional height
    assert abs(ev.getMisclosure()[0] + 1.0) < 1e-12
    ok, solution = ev.solve()
    assert ok and abs(solution[0] - 1.0) < 1e-9
    with pytest.raises(RuntimeError, match="evaluate"):
        ev.getMisclosure()
    ev.evaluate()
    # W = 1 - 1 at the solution
    assert abs(ev.getMisclosure()[0]) < 1e-9


def test_solve_then_set_solution_then_evaluate(ev):
    ok, sol = ev.solve()
    ev.setParameters(sol)
    ev.evaluate()
    assert len(ev.getMisclosure()) > 0
    assert len(ev.getFirstDesignMatrix()[2]) > 0


def test_solve_twice_no_reset(ev):
    ok1, sol1 = ev.solve()
    ok2, sol2 = ev.solve()
    assert ok1 and ok2
    assert norm(sol1 - sol2, np.inf) < 1.0


def test_solve_twice_with_reset(ev):
    params_initial = ev.getEstimatedParameters()
    _, sol1 = ev.solve()
    ev.setParameters(params_initial)
    _, sol2 = ev.solve()
    assert norm(sol1 - sol2, np.inf) < 1e-8


def test_point_frame_after_solve(ev):
    ev.solve()
    assert ev.getPoint("H4.XBPF.22716.E").getName() == "H4.XBPF.22716.E"
    assert ev.getFrame("testFrame").getName() == "testFrame"


def test_perturb_after_solve(ev):
    _, sol = ev.solve()
    sol[0] += 10.0
    ev.setParameters(sol)
    ev.evaluate()
    assert norm(ev.getMisclosure(), np.inf) > 1e-10


# --- getEstVector ---


def test_getEstVector_free_point(ev):
    """Fully free point: setParameters propagates through to the point's getEstVector."""
    pt = ev.getPoint("H4.XBPF.22716.E")
    assert len(pt.getRelativeUnknIndices()) == 3

    est_before = pt.getEstVector()
    assert len(est_before) == 3

    params = ev.getEstimatedParameters()
    uidx = pt.getFirstUidx()
    delta = 100.0
    params[uidx : uidx + 3] += delta
    ev.setParameters(params)
    assert norm(pt.getEstVector() - est_before - delta, np.inf) < 1e-10


def test_getEstVector_partial_point(ev):
    """Partially free point (Z fixed): only X,Y change after setParameters."""
    pt = ev.getPoint("partialPt")
    assert len(pt.getRelativeUnknIndices()) == 2  # X and Y free, Z fixed

    est_before = pt.getEstVector()
    assert len(est_before) == 3

    params = ev.getEstimatedParameters()
    uidx = pt.getFirstUidx()
    delta = 50.0
    params[uidx : uidx + 2] += delta
    ev.setParameters(params)

    est_after = pt.getEstVector()
    # X and Y should change by delta
    assert norm(est_after[:2] - est_before[:2] - delta, np.inf) < 1e-10
    # Z should not change
    assert abs(est_after[2] - est_before[2]) < 1e-10


def test_getEstVector_fixed_point(ev):
    """Fully fixed (CALA) point: getEstVector returns values, none change after setParameters."""
    pt = ev.getPoint("EHN1.ST.H4-4.")
    assert len(pt.getRelativeUnknIndices()) == 0

    est_before = pt.getEstVector()
    assert len(est_before) == 3

    ev.setParameters(ev.getEstimatedParameters() + 99.0)

    assert norm(pt.getEstVector() - est_before, np.inf) < 1e-10


# --- B matrix is negative identity ---


def test_B_is_negative_identity(ev):
    """B matrix should be -I for parametric observation models."""
    ev.evaluate()
    rows, cols, vals, nr, nc = ev.getSecondDesignMatrix()
    assert nr == nc  # square
    # all entries on diagonal
    assert np.array_equal(rows, cols)
    # all values are -1
    assert np.allclose(vals, -1.0)
    # one entry per row
    assert len(vals) == nr


# --- Solution quality ---


def test_solve_reduces_misclosure(ev):
    """Solving should reduce the misclosure significantly.

    The provisional coordinates in Title-Example.lgc2 are intentionally
    perturbed so that the initial misclosure is large and the reduction
    after solving is clearly visible.
    """
    ev.evaluate()
    w_before = norm(ev.getMisclosure())
    ok, sol = ev.solve()
    assert ok
    ev.setParameters(sol)
    ev.evaluate()
    w_after = norm(ev.getMisclosure())
    assert w_after / w_before < 1e-5


# --- Frame getEstVector ---


def test_getEstVector_free_frame(ev):
    """Free frame: setParameters propagates through to the frame's getEstVector."""
    frame = ev.getFrame("testFrame")
    rel = frame.getRelativeUnknIndices()
    assert len(rel) == 4

    est_before = frame.getEstVector()
    params = ev.getEstimatedParameters()
    uidx = frame.getFirstUidx()
    delta = 0.01
    params[uidx : uidx + len(rel)] += delta
    ev.setParameters(params)

    est_after = frame.getEstVector()
    # free components should change by delta
    assert norm(est_after[rel] - est_before[rel] - delta, np.inf) < 1e-10


def test_getEstVector_fixed_frame(ev):
    """Fixed frame (ROOT): getEstVector unchanged after setParameters."""
    root = ev.getFrame("ROOT")
    assert len(root.getRelativeUnknIndices()) == 0
    est_before = root.getEstVector()
    ev.setParameters(ev.getEstimatedParameters() + 99.0)
    assert norm(root.getEstVector() - est_before, np.inf) < 1e-10


def test_first_unknown_index_of_fixed_object():
    # P0 is fixed and the frame RX100 has no free parameter: neither has an unknown index
    ev = pyLGC.Evaluator(CHAIN_FILE)
    assert len(ev.getPoint("P0").getRelativeUnknIndices()) == 0
    with pytest.raises(RuntimeError, match="fixed"):
        ev.getPoint("P0").getFirstUidx()
    assert len(ev.getFrame("RX100").getRelativeUnknIndices()) == 0
    with pytest.raises(RuntimeError):
        ev.getFrame("RX100").getFirstUidx()
    assert ev.getPoint("P1").getFirstUidx() >= 0


# --- Covariances ---
# Levelling chain: P0 fixed, heights of P1..P10 unknown, one height difference of sigma 1 mm between
# neighbours. h_i is the sum of the first i differences, so Var(h_i) = i mm^2 and Cov(h_i, h_j) = min(i, j) mm^2.
# Covariances are in m^2.


@pytest.fixture
def chain():
    ev = pyLGC.Evaluator(CHAIN_FILE)
    ok, _ = ev.solve()
    assert ok
    return ev


def test_covariance_block(chain):
    i1 = chain.getPoint("P1").getFirstUidx()
    i10 = chain.getPoint("P10").getFirstUidx()
    Q = chain.getCovarianceBlock([i1, i10])
    assert norm(Q - 1e-6 * np.array([[1.0, 1.0], [1.0, 10.0]]), np.inf) < 1e-15


def test_propagate_covariance(chain):
    # Var(h10 - h1) = 10 + 1 - 2 * 1 = 9 mm^2, with J as dense array and as COO tuple
    n = chain.getProblemDimensions().UIndex
    i1 = chain.getPoint("P1").getFirstUidx()
    i10 = chain.getPoint("P10").getFirstUidx()
    J = np.zeros((1, n))
    J[0, i1] = -1.0
    J[0, i10] = 1.0
    assert abs(chain.propagateCovariance(J)[0, 0] - 9e-6) < 1e-15
    coo = (np.array([0, 0]), np.array([i1, i10]), np.array([-1.0, 1.0]), 1, n)
    assert abs(chain.propagateCovariance(coo)[0, 0] - 9e-6) < 1e-15


def test_relative_covariance(chain):
    C = chain.getRelativeCovariance("P1", "P10")
    assert norm(C - np.diag([0.0, 0.0, 9e-6]), np.inf) < 1e-15
    # frame RX100 is turned by 100 gon about X: the height difference becomes its Y axis
    C = chain.getRelativeCovariance("P1", "P10", "RX100")
    assert norm(C - np.diag([0.0, 9e-6, 0.0]), np.inf) < 1e-15


def test_relative_covariances(chain):
    # Var(h_j - h_i) = |j - i| mm^2: distant points, neighbours, a point with itself and the fixed P0
    pairs = [("P1", "P10"), ("P3", "P4"), ("P7", "P2"), ("P5", "P5"), ("P0", "P6")]
    variances = [9e-6, 1e-6, 5e-6, 0.0, 6e-6]
    C = chain.getRelativeCovariances(pairs)
    assert C.shape == (5, 3, 3)
    for k, variance in enumerate(variances):
        assert norm(C[k] - np.diag([0.0, 0.0, variance]), np.inf) < 1e-15
    # frame RX100 is turned by 100 gon about X: the height difference becomes its Y axis
    C = chain.getRelativeCovariances(pairs, "RX100")
    for k, variance in enumerate(variances):
        assert norm(C[k] - np.diag([0.0, variance, 0.0]), np.inf) < 1e-15
    # one frame per pair
    C = chain.getRelativeCovariances(pairs[:2], ["RX100", "ROOT"])
    assert norm(C[0] - np.diag([0.0, 9e-6, 0.0]), np.inf) < 1e-15
    assert norm(C[1] - np.diag([0.0, 0.0, 1e-6]), np.inf) < 1e-15
    assert chain.getRelativeCovariances([]).shape == (0, 3, 3)
    # entries with their own frame, the others use the argument
    C = chain.getRelativeCovariances([("P1", "P10", "RX100"), ("P3", "P4")])
    assert norm(C[0] - np.diag([0.0, 9e-6, 0.0]), np.inf) < 1e-15
    assert norm(C[1] - np.diag([0.0, 0.0, 1e-6]), np.inf) < 1e-15
    with pytest.raises(ValueError):
        chain.getRelativeCovariances([("P1", "P10", "RX100")], ["ROOT"])


def test_propagate_covariance_blocks(chain):
    # rows h10 - h1 and h4: Var = 9 and 4 mm^2, Cov(h10 - h1, h4) = min(10, 4) - min(1, 4) = 3 mm^2
    n = chain.getProblemDimensions().UIndex
    i1 = chain.getPoint("P1").getFirstUidx()
    i4 = chain.getPoint("P4").getFirstUidx()
    i10 = chain.getPoint("P10").getFirstUidx()
    J = (np.array([0, 0, 1]), np.array([i1, i10, i4]), np.array([-1.0, 1.0, 1.0]), 2, n)
    V = chain.propagateCovarianceBlocks(J, 1)
    assert V.shape == (2, 1, 1)
    assert abs(V[0, 0, 0] - 9e-6) < 1e-15
    assert abs(V[1, 0, 0] - 4e-6) < 1e-15
    B = chain.propagateCovarianceBlocks(J, 2)
    assert B.shape == (1, 2, 2)
    assert norm(B[0] - 1e-6 * np.array([[9.0, 3.0], [3.0, 4.0]]), np.inf) < 1e-15


def test_point_estimate(chain):
    # P1 and P10 are at X = 10 and 100 m; their heights are set to 0.2 and 0.5 m.
    # Frame RX100 is turned by 100 gon about X: the height axis of ROOT is its -Y axis.
    x = chain.getEstimatedParameters()
    x[chain.getPoint("P1").getFirstUidx()] = 0.2
    x[chain.getPoint("P10").getFirstUidx()] = 0.5
    chain.setParameters(x)
    assert norm(chain.getPointEstimate("P10") - [100.0, 0.0, 0.5], np.inf) < 1e-12
    assert (
        norm(chain.getPointEstimate("P10", "RX100") - [100.0, -0.5, 0.0], np.inf)
        < 1e-12
    )
    assert norm(chain.getPointEstimate("P0"), np.inf) < 1e-12

    assert (
        norm(chain.getRelativeEstimate("P1", "P10") - [90.0, 0.0, 0.3], np.inf) < 1e-12
    )
    assert (
        norm(
            chain.getRelativeEstimate("P1", "P10", "RX100") - [90.0, -0.3, 0.0], np.inf
        )
        < 1e-12
    )
    D = chain.getRelativeEstimates(
        [("P1", "P10"), ("P10", "P1", "RX100"), ("P0", "P10")]
    )
    assert D.shape == (3, 3)
    assert (
        norm(D - [[90.0, 0.0, 0.3], [-90.0, 0.3, 0.0], [100.0, 0.0, 0.5]], np.inf)
        < 1e-12
    )
    D = chain.getRelativeEstimates([("P1", "P10"), ("P1", "P10")], ["ROOT", "RX100"])
    assert norm(D - [[90.0, 0.0, 0.3], [90.0, -0.3, 0.0]], np.inf) < 1e-12
    assert chain.getRelativeEstimates([]).shape == (0, 3)

    with pytest.raises(RuntimeError, match="not known"):
        chain.getPointEstimate("NOPOINT")
    with pytest.raises(RuntimeError, match="not found"):
        chain.getPointEstimate("P1", "NOFRAME")
    with pytest.raises(RuntimeError, match="one per pair"):
        chain.getRelativeEstimates([("P1", "P10")], ["ROOT", "RX100"])


def test_point_covariance(chain):
    C = chain.getPointCovariance("P10")
    assert norm(C - np.diag([0.0, 0.0, 10e-6]), np.inf) < 1e-15
    C = chain.getPointCovariance("P10", "RX100")
    assert norm(C - np.diag([0.0, 10e-6, 0.0]), np.inf) < 1e-15


def test_covariance_needs_solve():
    ev = pyLGC.Evaluator(CHAIN_FILE)
    with pytest.raises(RuntimeError, match="solve"):
        ev.getRelativeCovariance("P1", "P10")
    with pytest.raises(RuntimeError, match="solve"):
        ev.getRelativeCovariances([("P1", "P10")])
    ev.solve()
    ev.getRelativeCovariance("P1", "P10")
    ev.setParameters(ev.getEstimatedParameters())
    with pytest.raises(RuntimeError, match="solve"):
        ev.getCovarianceBlock([0])
    with pytest.raises(RuntimeError, match="solve"):
        ev.propagateCovarianceBlocks(np.ones((1, len(ev.getEstimatedParameters()))), 1)


def test_covariance_invalid_requests(chain):
    n = chain.getProblemDimensions().UIndex
    with pytest.raises(RuntimeError, match="outside"):
        chain.getCovarianceBlock([n])
    with pytest.raises(RuntimeError):
        chain.propagateCovariance(np.ones((1, n + 1)))
    with pytest.raises(RuntimeError, match="not found"):
        chain.getRelativeCovariance("P1", "P10", "NOFRAME")
    with pytest.raises(RuntimeError, match="multiple"):
        chain.propagateCovarianceBlocks(np.ones((2, n)), 3)
    with pytest.raises(RuntimeError, match="not found"):
        chain.getRelativeCovariances([("P1", "P10")], "NOFRAME")
    with pytest.raises(RuntimeError, match="one per pair"):
        chain.getRelativeCovariances([("P1", "P10")], ["ROOT", "RX100"])


# ---------------------------------------------------------------------------
# Observations
# ---------------------------------------------------------------------------

POINT_SIGMA_INPUT = """*TITR
Point with sigma and an OBSXYZ of it
*OLOC
*INSTR
*POIN
A 1 2 3 SX 1 SY 2 SZ 3
*OBSXYZ
A 1 2 3 1 1 1
*END
"""


def test_observations_get():
    ev = pyLGC.Evaluator(CHAIN_FILE)
    with pytest.raises(RuntimeError, match="evaluate"):
        ev.getObservations()
    ev.evaluate()
    L = ev.getObservations()
    # the ten DVER of the chain, all 0
    assert len(L) == ev.getProblemDimensions().OIndex == 10
    assert norm(L, np.inf) == 0.0


def test_observations_change_misclosure():
    ev = pyLGC.Evaluator(CHAIN_FILE)
    ev.evaluate()
    w0 = ev.getMisclosure()
    e = np.linspace(1e-6, 1e-5, 10)
    ev.setObservations(ev.getObservations() + e)
    with pytest.raises(RuntimeError, match="evaluate"):
        ev.getMisclosure()
    ev.evaluate()
    # W = F(x) - L at unchanged parameters
    assert norm(ev.getMisclosure() - w0 + e, np.inf) < 1e-15


def test_solve_uses_observations():
    ev = pyLGC.Evaluator(CHAIN_FILE)
    ev.setObservations(np.full(10, 1e-3))
    ok, _ = ev.solve()
    assert ok
    # DVER Pi Pj d means Z(Pj) - Z(Pi) = d: from the fixed P0 the chain climbs 1 mm per point
    for k in range(1, 11):
        assert abs(ev.getPoint(f"P{k}").getEstVector()[2] - k * 1e-3) < 1e-12
    # the covariances do not depend on the observations
    assert abs(ev.getPointCovariance("P10")[2, 2] - 10e-6) < 1e-15
    ev.evaluate()
    ev.setObservations(ev.getObservations())
    with pytest.raises(RuntimeError, match="solve"):
        ev.getPointCovariance("P10")


def test_calc_meas_point_with_sigma(tmp_path):
    path = tmp_path / "pointSigma.lgc2"
    path.write_text(POINT_SIGMA_INPUT)
    ev = pyLGC.Evaluator(str(path))
    ev.evaluate()
    # OBSXYZ and the point with sigma both calculate the coordinates of A
    assert norm(ev.getCalcMeas() - [1.0, 2.0, 3.0, 1.0, 2.0, 3.0], np.inf) < 1e-12
    ev.setParameters(ev.getEstimatedParameters() + [0.1, 0.2, 0.3])
    ev.evaluate()
    calc = ev.getCalcMeas()
    assert norm(calc - [1.1, 2.2, 3.3, 1.1, 2.2, 3.3], np.inf) < 1e-12
    assert norm(calc - ev.getObservations() - ev.getMisclosure(), np.inf) == 0.0


def test_set_observations_wrong_dimension():
    ev = pyLGC.Evaluator(CHAIN_FILE)
    with pytest.raises(RuntimeError, match="wrong dimension"):
        ev.setObservations(np.zeros(11))


def test_observations_point_with_sigma(tmp_path):
    path = tmp_path / "pointSigma.lgc2"
    path.write_text(POINT_SIGMA_INPUT)
    ev = pyLGC.Evaluator(str(path))
    ev.evaluate()
    L = ev.getObservations()
    # OBSXYZ first, then the point with sigma, observed at its provisional coordinates
    assert norm(L - [1.0, 2.0, 3.0, 1.0, 2.0, 3.0], np.inf) == 0.0
    # observe A 1 mm further in X, Y and Z through its sigmas (1, 2, 3 mm) against the OBSXYZ (1, 1, 1 mm):
    # the weighted means move by 1/2, 1/5 and 1/10 mm
    L[3:] += 1e-3
    ev.setObservations(L)
    ok, _ = ev.solve()
    assert ok
    A = ev.getPoint("A").getEstVector()
    assert norm(A - [1.0005, 2.0002, 3.0001], np.inf) < 1e-12
    bad = L.copy()
    bad[3] = np.nan
    with pytest.raises(RuntimeError, match="finite"):
        ev.setObservations(bad)


RADI_INPUT = """*TITR
P with an OBSXYZ at its provisional position and a RADI of bearing 0, which calculates -(X - Xprov); all with 1 mm
*OLOC
*INSTR
*POIN
P 10 20 0
*RADI 1
P 0
*OBSXYZ
P 10 20 0 1 1 1
*END
"""


def test_observations_radi(tmp_path):
    path = tmp_path / "radi.lgc2"
    path.write_text(RADI_INPUT)
    ev = pyLGC.Evaluator(str(path))
    ev.evaluate()
    L = ev.getObservations()
    # the RADI is the row of input line 8, its observed offset is 0 unless given
    (row,) = [i for i, line in ev.getObsIndexToLineNumber().items() if line == 8]
    assert L[row] == 0.0
    # an observed offset of 2 mm: X is the mean of the OBSXYZ at 0 and of the RADI at -2 mm
    L[row] = 2e-3
    ev.setObservations(L)
    ok, _ = ev.solve()
    assert ok
    assert (
        norm(ev.getPoint("P").getEstVector() - [10.0 - 1e-3, 20.0, 0.0], np.inf) < 1e-10
    )
