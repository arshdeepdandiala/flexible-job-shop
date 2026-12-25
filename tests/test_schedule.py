import dataclasses

import pytest

from flexible_job_shop.schedule import Schedule, ScheduledOperation, ScheduleError, check

# Feasible schedule of the tiny instance (same as cpp/tests/test_dispatch.cpp): makespan 8.
GOOD = (
    ScheduledOperation(0, 0, 2, 5),
    ScheduledOperation(1, 1, 5, 7),
    ScheduledOperation(2, 0, 0, 2),
    ScheduledOperation(3, 1, 2, 5),
    ScheduledOperation(4, 2, 0, 2),
    ScheduledOperation(5, 1, 7, 8),
)


def with_op(i, **changes):
    ops = list(GOOD)
    ops[i] = dataclasses.replace(ops[i], **changes)
    return tuple(ops)


def test_good_schedule_passes(tiny):
    assert check(tiny, Schedule(GOOD, 8)) == 8


@pytest.mark.parametrize(
    ("ops", "makespan", "message"),
    [
        (GOOD[:-1], 8, "not scheduled"),
        (GOOD + (GOOD[0],), 8, "twice"),
        (with_op(4, machine=0), 8, "eligible"),
        (with_op(0, end=6), 8, "lasts"),
        (with_op(1, start=4, end=6), 8, "starts before"),  # before op0 ends (route)
        (with_op(5, start=6, end=7), 8, "overlap"),  # with op1 on machine 1
        (GOOD, 9, "reported makespan"),
    ],
)
def test_checker_catches_each_violation(tiny, ops, makespan, message):
    with pytest.raises(ScheduleError, match=message):
        check(tiny, Schedule(ops, makespan))


def test_machine_sequences(tiny):
    assert Schedule(GOOD, 8).machine_sequences(3) == [[2, 0], [3, 1, 5], [4]]
