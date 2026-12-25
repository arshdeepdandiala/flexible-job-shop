#include <gtest/gtest.h>

#include <sstream>
#include <stdexcept>

#include "fjs/instance.hpp"
#include "helpers.hpp"

using namespace fjs;

TEST(Instance, ParsesTinyInstance) {
    const Instance inst = test::from_text(test::kTiny);
    EXPECT_EQ(inst.n_jobs(), 3);
    EXPECT_EQ(inst.n_machines(), 3);
    EXPECT_EQ(inst.n_operations(), 6);
    EXPECT_EQ(inst.p(0, 0), 3);
    EXPECT_EQ(inst.p(0, 1), 5);
    EXPECT_EQ(inst.p(0, 2), 0);  // not eligible
    EXPECT_EQ(inst.min_p(0), 3);
    EXPECT_EQ(inst.job(3), 1);
    EXPECT_EQ(inst.index_in_job(3), 1);
    EXPECT_EQ(inst.job_prev(2), -1);
    EXPECT_EQ(inst.job_next(2), 3);
    EXPECT_EQ(inst.job_next(3), -1);
    EXPECT_EQ(inst.alternatives(4).size(), 1u);
}

TEST(Instance, RejectsMalformedFiles) {
    EXPECT_THROW(test::from_text("2 2 1\n1 1 1 5\n"), std::runtime_error);    // second job missing
    EXPECT_THROW(test::from_text("1 2 1\n1 1 3 5\n"), std::runtime_error);    // machine 3 of 2
    EXPECT_THROW(test::from_text("1 2 1\n1 1 1 0\n"), std::runtime_error);    // zero duration
    EXPECT_THROW(test::from_text("1 2 1\n1 1 1 5 7\n"), std::runtime_error);  // trailing number
    EXPECT_NO_THROW(test::from_text("1 2 1.5\n1 2 1 5 2 4\n"));
}

TEST(Instance, LoadsBenchmarks) {
    const Instance mk01 = test::benchmark("mk01");
    EXPECT_EQ(mk01.n_jobs(), 10);
    EXPECT_EQ(mk01.n_machines(), 6);
    EXPECT_EQ(mk01.n_operations(), 55);
    const Instance dpp13 = test::benchmark("dpp13a");
    EXPECT_EQ(dpp13.n_operations(), 387);
    EXPECT_EQ(dpp13.n_machines(), 10);
}
