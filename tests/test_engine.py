"""The C++ engine's schedules, checked by the Python checker. Skipped if the engine is not built."""

import pytest

from flexible_job_shop.data import load_instance
from flexible_job_shop.solve import DEFAULT_ENGINE, run_engine, run_hybrid

pytestmark = pytest.mark.skipif(not DEFAULT_ENGINE.exists(), reason="C++ engine not built (cpp/build/fjs_solve)")


@pytest.mark.parametrize("name", ["mk01", "mk10", "dpp01a"])
@pytest.mark.parametrize("rule", ["spt", "mwkr", "mopnr", "ect", "best"])
def test_dispatch_schedules_pass_the_checker(name, rule):
    run = run_engine(load_instance(name), "dispatch", rule=rule)
    assert run.makespan > 0


@pytest.mark.parametrize("name", ["mk04", "dpp07a"])
def test_tabu_schedules_pass_the_checker_and_improve(name):
    inst = load_instance(name)
    start = run_engine(inst, "dispatch").makespan
    run = run_engine(inst, "tabu", iterations=3000, seconds=0, threads=2, seed=5)
    assert run.makespan <= start
    assert run.detail["start_makespan"] == start
    assert run.trace[-1][1] == run.makespan


def test_hybrid_is_never_worse_than_its_tabu_start():
    run = run_hybrid(load_instance("mk06"), seconds=4, tabu_seconds=1, threads=2)
    assert run.makespan <= run.detail["tabu_makespan"]
