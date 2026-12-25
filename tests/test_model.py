from flexible_job_shop.data import load_instance
from flexible_job_shop.model import solve_cpsat
from flexible_job_shop.schedule import check


def test_cpsat_solves_tiny_to_optimality(tiny):
    res = solve_cpsat(tiny, seconds=10, workers=1)
    assert res.status == "OPTIMAL"
    assert check(tiny, res.schedule) == res.makespan == res.lower_bound
    assert res.makespan == 7  # proven by CP-SAT; the C++ tabu search must reach it too (cpp tests)


def test_cpsat_proves_mk01_optimum():
    inst = load_instance("mk01")
    res = solve_cpsat(inst, seconds=60, workers=2)
    assert res.makespan == 40  # published optimum
    assert res.status == "OPTIMAL"
    assert check(inst, res.schedule) == 40


def test_hint_and_horizon_keep_a_known_schedule(tiny):
    first = solve_cpsat(tiny, seconds=10, workers=1)
    again = solve_cpsat(tiny, seconds=10, workers=1, horizon=first.makespan, hint=first.schedule)
    assert again.makespan == first.makespan
