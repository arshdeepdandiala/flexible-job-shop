import pytest

from flexible_job_shop.data import instance_names, load_bounds, load_instance, parse_fjs


def test_parse_tiny(tiny):
    assert (tiny.n_jobs, tiny.n_machines, tiny.n_operations) == (3, 3, 6)
    assert tiny.operations[0].p == {0: 3, 1: 5}
    assert tiny.jobs[1] == (2, 3)
    assert tiny.operations[3].job == 1 and tiny.operations[3].index == 1


@pytest.mark.parametrize(
    "text",
    [
        "2 2 1\n1 1 1 5\n",  # second job missing
        "1 2 1\n1 1 3 5\n",  # machine 3 of 2
        "1 2 1\n1 1 1 0\n",  # zero duration
        "1 2 1\n1 1 1 5 7\n",  # trailing number
    ],
)
def test_parse_rejects_bad_files(text):
    with pytest.raises(ValueError):
        parse_fjs(text)


def test_all_benchmarks_load_and_respect_published_bounds():
    bounds = load_bounds()
    assert len(bounds) == 28
    for name in instance_names():
        inst = load_instance(name)
        b = bounds[name]
        assert b.lower_bound <= b.best_known
        assert (b.status == "optimal") == (b.lower_bound == b.best_known)
        # Our cheap bound can never exceed a published lower bound: a check that file and row match.
        assert inst.trivial_lower_bound() <= b.lower_bound, name


def test_benchmark_sizes():
    assert load_instance("mk01").n_operations == 55
    assert load_instance("dpp13a").n_operations == 387
    assert round(load_instance("mk02").flexibility(), 1) == 4.1
