import pytest

from flexible_job_shop.data import parse_fjs

# Same tiny instance as cpp/tests/helpers.hpp: 3 jobs, 3 machines, 6 operations.
TINY = """3 3 1.7
2 2 1 3 2 5 1 2 2
2 2 1 2 3 4 2 2 3 3 3
2 1 3 2 2 1 4 2 1
"""


@pytest.fixture
def tiny():
    return parse_fjs(TINY, name="tiny")
