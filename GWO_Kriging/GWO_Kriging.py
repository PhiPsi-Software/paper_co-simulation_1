#!/usr/bin/env python
# -*- coding: utf-8 -*-

import warnings
from pathlib import Path

import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
from sklearn.exceptions import ConvergenceWarning
from sklearn.gaussian_process import GaussianProcessRegressor
from sklearn.gaussian_process.kernels import Matern, ConstantKernel as C, WhiteKernel
from sklearn.preprocessing import StandardScaler, PowerTransformer
from sklearn.model_selection import ShuffleSplit, cross_val_score
from sklearn.compose import TransformedTargetRegressor
from pymoo.core.problem import Problem
from pymoo.algorithms.moo.nsga2 import NSGA2
from pymoo.termination import get_termination
from pymoo.optimize import minimize

# ========== Global matplotlib font settings ==========
plt.rcParams["font.family"] = "Times New Roman"
plt.rcParams["mathtext.fontset"] = "stix"

warnings.filterwarnings("ignore", category=ConvergenceWarning)

# ========== Step 1. Read data ==========
FILE = Path(r"D:\ZL-Work\ALL_SJ\G_SJ2.xlsx")  # Change to your file path
df = pd.read_excel(FILE, engine="openpyxl")
Xraw = df.iloc[:, 0:5].values             # X1~X5
Yraw = df.iloc[:, 5:7].values.astype(float)  # Y1, Y2

# ========== Step 2. Data normalization ==========
scaler_X = StandardScaler().fit(Xraw)
X = scaler_X.transform(Xraw)

cv = ShuffleSplit(n_splits=5, test_size=0.25, random_state=0)

# ========== Step 3. Kernel function ==========
def make_kernel(p):
    β = np.clip(p[0], 1e-2, 1e3)
    θ = np.clip(p[1:6], 1e-2, 1e2)
    σ2 = np.clip(p[6]**2, 1e-8, 1e-1)
    return C(β) * Matern(length_scale=θ, nu=1.5) + WhiteKernel(σ2)

# ========== Step 4. Grey Wolf Optimizer ==========
def gwo(pop, dim, lb, ub, fobj, iters, seed=0, patience=40):
    rng = np.random.default_rng(seed)
    wolves = rng.uniform(lb, ub, (pop, dim))
    fitness = np.array([fobj(w) for w in wolves])
    best, stall = fitness.min(), 0
    for t in range(iters):
        idx = np.argsort(fitness)
        α, β, δ = wolves[idx[:3]]
        a = 2 - 2 * t / (iters - 1)
        for i, w in enumerate(wolves):
            for leader in (α, β, δ):
                r1, r2 = rng.random(dim), rng.random(dim)
                A, Cc = 2 * a * r1 - a, 2 * r2
                D = np.abs(Cc * leader - w)
                w += leader - A * D
            wolves[i] = np.clip(w, lb, ub)
        fitness = np.array([fobj(w) for w in wolves])
        if fitness.min() < best - 1e-4:
            best, stall = fitness.min(), 0
        else:
            stall += 1
        if stall >= patience:
            break
    return wolves[fitness.argmin()]

# ========== Step 5. Surrogate model training ==========
dim = 7
lb = np.array([1e-2] + [1e-2] * 5 + [1e-4])
ub = np.array([1e3] + [1e2] * 5 + [1.0])

models, report = [], {}
for j, name in enumerate(['Y1', 'Y2']):
    y = Yraw[:, j]
    print(f"\n🔍 Optimizing {name}")
    if name == 'Y2':
        def builder(p):
            gpr = GaussianProcessRegressor(kernel=make_kernel(p),
                                           normalize_y=True, optimizer=None)
            return TransformedTargetRegressor(
                regressor=gpr,
                transformer=PowerTransformer(method='yeo-johnson'))
    else:
        def builder(p):
            return GaussianProcessRegressor(kernel=make_kernel(p),
                                            normalize_y=True, optimizer=None)

    def fobj(p):
        model = builder(p)
        return -cross_val_score(model, X, y, cv=cv, scoring='r2', n_jobs=-1).mean()

    best_p = gwo(200, dim, lb, ub, fobj, 600, seed=0 + j)
    final = builder(best_p)

    gpr = final.regressor if isinstance(final, TransformedTargetRegressor) else final
    gpr.optimizer, gpr.n_restarts_optimizer = 'fmin_l_bfgs_b', 15
    final.fit(X, y)

    r2 = cross_val_score(final, X, y, cv=cv, scoring='r2', n_jobs=-1).mean()
    print(f"     CV R² = {r2:.4f}")
    models.append(final)
    report[name] = r2

print("\n=== Surrogate Model CV R² ===")
for k, v in report.items():
    print(f"{k}: {v:.4f}")

# ========== Step 7. NSGA-II Multi-objective Optimization ==========
OBJ_DIR = np.array([+1, -1])
POP = 100
NSGA_ITER = 200
SEED = 0
xl, xu = X.min(0), X.max(0)

class Surrogate(Problem):
    def __init__(self):
        super().__init__(n_var=5, n_obj=2, n_constr=2, xl=xl, xu=xu)
    def _evaluate(self, P, out, **_):
        F = np.column_stack([m.predict(P) for m in models])
        out['F'] = F * (-OBJ_DIR)
        out['G'] = np.column_stack([-F[:, 0], -F[:, 1]])

res = minimize(Surrogate(), NSGA2(pop_size=POP),
               get_termination('n_gen', NSGA_ITER),
               seed=SEED, verbose=False)

pareto_F = -res.F * OBJ_DIR
pareto_X = scaler_X.inverse_transform(res.X)
pareto_df = pd.DataFrame(np.hstack([pareto_X, pareto_F]),
                         columns=[f'X{i}' for i in range(1, 6)] + ['Y1', 'Y2'])

print("\n=== Pareto solution set (first 10) ===")
print(pareto_df.head(10).to_string(index=False))

plt.figure(figsize=(6, 5))
plt.scatter(pareto_F[:, 0], pareto_F[:, 1], alpha=.7)
plt.xlabel("Y1", fontsize=12)
plt.ylabel("Y2", fontsize=12)
plt.title("Pareto Front")
plt.grid(True)
plt.tight_layout()
plt.show()
