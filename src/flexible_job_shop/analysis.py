"""Tables and charts from results/runs.csv and results/traces.jsonl.

python -m flexible_job_shop.analysis      # writes results/summary.csv, results/*.md tables, results/*.png
"""

from __future__ import annotations

import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import pandas as pd  # noqa: E402

from flexible_job_shop.data import REPO_ROOT  # noqa: E402

RESULTS = REPO_ROOT / "results"

# Validated categorical slots 1-3 (blue, orange, aqua) and text inks; see docs/results.md.
COLORS = {"tabu": "#257de0", "cpsat": "#f47230", "hybrid": "#00b894"}
INK, INK_2, GRID = "#191919", "#666666", "#e5e5e5"
FAMILY_LABEL = {"brandimarte": "Brandimarte (mk)", "dauzere_peres_paulli": "Dauzère-Pérès & Paulli (dpp)"}


def load_runs(path: Path | None = None) -> pd.DataFrame:
    return pd.read_csv(path or RESULTS / "runs.csv")


def summary(runs: pd.DataFrame) -> pd.DataFrame:
    """One row per instance: best known, lower bound, and the mean and best makespan of each config."""
    agg = runs.groupby(["instance", "config"])["makespan"].agg(["mean", "min"]).unstack("config")
    cols = {}
    for config in runs["config"].unique():
        cols[f"{config}"] = agg[("mean", config)]
        if runs.loc[runs["config"] == config, "seed"].nunique() > 1:
            cols[f"{config}_best"] = agg[("min", config)]
    table = pd.DataFrame(cols)
    meta = runs.groupby("instance")[["family", "best_known", "lower_bound"]].first()
    lb = runs[runs["config"] == "cpsat_60s"].set_index("instance")["cpsat_lower_bound"].rename("cpsat_60s_lb")
    status = (
        runs[runs["config"] == "cpsat_60s"]
        .set_index("instance")["detail"]
        .map(lambda d: json.loads(d).get("status", ""))
        .rename("cpsat_60s_status")
    )
    out = meta.join(table).join(lb).join(status)
    order = {name: k for k, name in enumerate(runs["instance"].drop_duplicates())}
    return out.sort_index(key=lambda idx: idx.map(order))


def gap(value: pd.Series | float, best_known: pd.Series | float):
    return 100 * (value - best_known) / best_known


def family_table(summ: pd.DataFrame, configs: list[str]) -> pd.DataFrame:
    """Mean gap to best known per family, and how often each config matches the best known."""
    rows = []
    for family, part in summ.groupby("family", sort=False):
        row = {"family": FAMILY_LABEL.get(family, family), "instances": len(part)}
        for c in configs:
            if c in part:
                row[f"{c} gap %"] = round(gap(part[c], part["best_known"]).mean(), 2)
                row[f"{c} hits"] = int((part[c].round(6) <= part["best_known"]).sum())
        rows.append(row)
    return pd.DataFrame(rows)


def head_to_head(summ: pd.DataFrame, a: str, b: str) -> pd.DataFrame:
    """Per family: instances where a is better, tied, worse than b (mean makespan)."""
    rows = []
    for family, part in summ.groupby("family", sort=False):
        d = part[a] - part[b]
        rows.append(
            {
                "family": FAMILY_LABEL.get(family, family),
                f"{a} better": int((d < -1e-9).sum()),
                "tie": int((d.abs() <= 1e-9).sum()),
                f"{b} better": int((d > 1e-9).sum()),
            }
        )
    return pd.DataFrame(rows)


def _style(ax) -> None:
    ax.spines[["top", "right"]].set_visible(False)
    ax.spines[["left", "bottom"]].set_color(INK_2)
    ax.tick_params(colors=INK_2, labelcolor=INK, labelsize=9)
    ax.grid(axis="x", color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)


def plot_gaps(summ: pd.DataFrame, path: Path, a: str = "tabu_60s", b: str = "cpsat_60s") -> None:
    """Dumbbell chart: gap to best known per instance, tabu vs CP-SAT, one panel per family."""
    families = list(summ["family"].drop_duplicates())
    heights = [len(summ[summ["family"] == f]) for f in families]
    fig, axes = plt.subplots(
        1,
        len(families),
        figsize=(11, 0.32 * max(heights) + 1.6),
        gridspec_kw={"width_ratios": [1] * len(families)},
    )
    for ax, family in zip(axes, families, strict=True):
        part = summ[summ["family"] == family].iloc[::-1]
        y = range(len(part))
        ga, gb = gap(part[a], part["best_known"]), gap(part[b], part["best_known"])
        ax.hlines(y, ga.combine(gb, min), ga.combine(gb, max), color=GRID, linewidth=2, zorder=1)
        ax.scatter(
            gb,
            y,
            s=46,
            color=COLORS["cpsat"],
            label="CP-SAT, 4 workers",
            zorder=3,
            edgecolor="white",
            linewidth=1.5,
        )
        ax.scatter(
            ga,
            y,
            s=46,
            color=COLORS["tabu"],
            label="C++ tabu search, 4 threads (mean of seeds)",
            zorder=3,
            edgecolor="white",
            linewidth=1.5,
        )
        ax.set_yticks(list(y), part.index)
        ax.axvline(0, color=INK_2, linewidth=0.8)
        ax.set_xlabel("gap to best known makespan (%), 60 s; one dot = tied", color=INK, fontsize=9)
        ax.set_title(FAMILY_LABEL.get(family, family), color=INK, fontsize=11, loc="left")
        ax.set_xlim(left=min(-0.3, ax.get_xlim()[0]))
        _style(ax)
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="upper center", ncol=2, frameon=False, fontsize=9, labelcolor=INK)
    fig.tight_layout(rect=(0, 0, 1, 0.93))
    fig.savefig(path, dpi=150)
    plt.close(fig)


def load_traces(path: Path | None = None) -> list[dict]:
    path = path or RESULTS / "traces.jsonl"
    return [json.loads(line) for line in path.read_text().splitlines() if line.strip()]


def plot_convergence(traces: list[dict], summ: pd.DataFrame, instances: list[str], path: Path) -> None:
    """Best makespan over time (log scale), tabu vs CP-SAT vs hybrid, 60 s runs."""
    # Drawn hybrid first so tabu stays visible where they share the same first 5 s.
    series = [
        ("hybrid_60s", 101, "hybrid", "5 s tabu, then CP-SAT"),
        ("cpsat_60s", 0, "cpsat", "CP-SAT, 4 workers"),
        ("tabu_60s", 101, "tabu", "C++ tabu, 4 threads"),
    ]
    fig, axes = plt.subplots(1, len(instances), figsize=(5.5 * len(instances), 3.8))
    for ax, name in zip(axes, instances, strict=True):
        for config, seed, key, label in series:
            tr = next(
                (t for t in traces if t["instance"] == name and t["config"] == config and t["seed"] == seed), None
            )
            if not tr:
                continue
            ts = [max(t, 0.01) for t, _ in tr["trace"]] + [60.0]
            cs = [c for _, c in tr["trace"]] + [tr["trace"][-1][1]]
            ax.step(ts, cs, where="post", color=COLORS[key], linewidth=2, label=label)
        bk = summ.loc[name, "best_known"]
        ax.axhline(bk, color=INK_2, linewidth=1, linestyle="--")
        ax.annotate(
            f"best known {bk}", (0.012, bk), textcoords="offset points", xytext=(0, 4), color=INK_2, fontsize=8
        )
        ax.set_xscale("log")
        ax.set_xlim(0.01, 60)
        top = summ.loc[name, "dispatch_best"] if "dispatch_best" in summ else None
        if top is not None:
            ax.set_ylim(bk - 0.01 * bk, bk + 0.6 * (top - bk))
        ax.set_xlabel("seconds (log scale)", color=INK, fontsize=9)
        ax.set_ylabel("best makespan found", color=INK, fontsize=9)
        ax.set_title(name, color=INK, fontsize=11, loc="left")
        _style(ax)
        ax.grid(axis="y", color=GRID, linewidth=0.8)
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="upper center", ncol=3, frameon=False, fontsize=9, labelcolor=INK)
    fig.tight_layout(rect=(0, 0, 1, 0.9))
    fig.savefig(path, dpi=150)
    plt.close(fig)


def main() -> None:
    runs = load_runs()
    summ = summary(runs)
    summ.round(2).to_csv(RESULTS / "summary.csv")
    configs = [
        "dispatch_best",
        "tabu_10s",
        "cpsat_10s",
        "tabu_60s",
        "cpsat_60s",
        "hybrid_60s",
        "tabu_10s_1t",
        "notabu_10s_1t",
    ]
    fam = family_table(summ, [c for c in configs if c in summ])
    parts = [
        "## Mean gap to best known, and instances where the best known was matched\n",
        fam.to_markdown(index=False),
    ]
    for a, b in [
        ("tabu_10s", "cpsat_10s"),
        ("tabu_60s", "cpsat_60s"),
        ("hybrid_60s", "cpsat_60s"),
        ("tabu_10s_1t", "notabu_10s_1t"),
    ]:
        if a in summ and b in summ:
            parts += [
                f"\n## {a} vs {b} (mean makespan per instance)\n",
                head_to_head(summ, a, b).to_markdown(index=False),
            ]
    (RESULTS / "tables.md").write_text("\n".join(parts) + "\n")
    if {"tabu_60s", "cpsat_60s"} <= set(summ):
        plot_gaps(summ, RESULTS / "gap_60s.png")
    if (RESULTS / "traces.jsonl").exists():
        plot_convergence(load_traces(), summ, ["mk10", "dpp13a"], RESULTS / "convergence.png")
    print((RESULTS / "tables.md").read_text())


if __name__ == "__main__":
    main()
