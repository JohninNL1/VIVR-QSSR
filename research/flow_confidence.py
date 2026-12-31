"""Experimental tile correction selector, offline only.

Predict whether a candidate translation improves on the game's vector.
Feature columns: game residual, flow residual, runner-up gap, luma span,
relative depth spread, vector spread. Inputs are normalized by the caller.
Always apply validity, UI, reset and silhouette gates outside the model.
"""
from dataclasses import dataclass

import numpy as np


@dataclass
class FlowConfidence:
    hidden: np.ndarray
    bias: np.ndarray
    output: np.ndarray
    offset: float

    def predict(self, features):
        x = np.asarray(features, dtype=np.float64)
        if x.ndim != 2 or x.shape[1] != 6 or not np.isfinite(x).all():
            raise ValueError("expected six finite features per tile")
        h = np.maximum(0, np.einsum("ni,ij->nj", x, self.hidden) + self.bias)
        logits = np.clip(np.einsum("ni,i->n", h, self.output) + self.offset, -30, 30)
        return 1 / (1 + np.exp(-logits))

    @classmethod
    def fit(cls, features, improved, seed=7, epochs=120):
        x = np.asarray(features, dtype=np.float64)
        y = np.asarray(improved, dtype=np.float64)
        if not len(x) or y.shape != (len(x),) or not np.isin(y, [0, 1]).all():
            raise ValueError("expected a nonempty binary label vector")
        rng = np.random.default_rng(seed)
        model = cls(rng.normal(0, .4, (6, 8)), np.zeros(8), rng.normal(0, .4, 8), 0.)
        model.predict(x)
        for _ in range(epochs):
            order = rng.permutation(len(x))
            for start in range(0, len(x), 256):
                ids = order[start:start + 256]
                batch = x[ids]
                h = np.maximum(0, np.einsum("ni,ij->nj", batch, model.hidden) + model.bias)
                d = (model.predict(batch) - y[ids]) / len(ids)
                dh = (d[:, None] * model.output) * (h > 0)
                model.hidden -= .08 * (np.einsum("ni,nj->ij", batch, dh))
                model.bias -= .08 * dh.sum(0)
                model.output -= .08 * (np.einsum("ni,n->i", h, d))
                model.offset -= .08 * d.sum()
        return model
