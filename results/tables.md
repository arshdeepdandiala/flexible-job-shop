## Mean gap to best known, and instances where the best known was matched

| family                       |   instances |   dispatch_best gap % |   dispatch_best hits |   tabu_10s gap % |   tabu_10s hits |   cpsat_10s gap % |   cpsat_10s hits |   tabu_60s gap % |   tabu_60s hits |   cpsat_60s gap % |   cpsat_60s hits |   hybrid_60s gap % |   hybrid_60s hits |   tabu_10s_1t gap % |   tabu_10s_1t hits |   notabu_10s_1t gap % |   notabu_10s_1t hits |
|:-----------------------------|------------:|----------------------:|---------------------:|-----------------:|----------------:|------------------:|-----------------:|-----------------:|----------------:|------------------:|-----------------:|-------------------:|------------------:|--------------------:|-------------------:|----------------------:|---------------------:|
| Brandimarte (mk)             |          10 |                 20.28 |                    1 |             1.24 |               6 |              3.31 |                6 |             0.61 |               6 |              1.76 |                6 |               0.69 |                 6 |                1.46 |                  6 |                  3.11 |                    3 |
| Dauzère-Pérès & Paulli (dpp) |          18 |                 22.73 |                    0 |             1.93 |               0 |              4.42 |                0 |             1.52 |               0 |              3.32 |                2 |               1.93 |                 0 |                2.31 |                  0 |                  7.34 |                    0 |

## tabu_10s vs cpsat_10s (mean makespan per instance)

| family                       |   tabu_10s better |   tie |   cpsat_10s better |
|:-----------------------------|------------------:|------:|-------------------:|
| Brandimarte (mk)             |                 2 |     6 |                  2 |
| Dauzère-Pérès & Paulli (dpp) |                15 |     0 |                  3 |

## tabu_60s vs cpsat_60s (mean makespan per instance)

| family                       |   tabu_60s better |   tie |   cpsat_60s better |
|:-----------------------------|------------------:|------:|-------------------:|
| Brandimarte (mk)             |                 2 |     8 |                  0 |
| Dauzère-Pérès & Paulli (dpp) |                13 |     0 |                  5 |

## hybrid_60s vs cpsat_60s (mean makespan per instance)

| family                       |   hybrid_60s better |   tie |   cpsat_60s better |
|:-----------------------------|--------------------:|------:|-------------------:|
| Brandimarte (mk)             |                   2 |     8 |                  0 |
| Dauzère-Pérès & Paulli (dpp) |                  12 |     0 |                  6 |

## tabu_10s_1t vs notabu_10s_1t (mean makespan per instance)

| family                       |   tabu_10s_1t better |   tie |   notabu_10s_1t better |
|:-----------------------------|---------------------:|------:|-----------------------:|
| Brandimarte (mk)             |                    5 |     3 |                      2 |
| Dauzère-Pérès & Paulli (dpp) |                   18 |     0 |                      0 |
