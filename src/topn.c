/*
 * kit : Useful R Functions Implemented in C
 * Copyright (C) 2020-2025  Morgan Jacob
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "kit.h"

/*
 * Bounded top-n selection, also used for long numeric vectors (> INT_MAX
 * elements) (#83) where a full order() index would need ~8 bytes/element.
 *
 * The previous radix order() path allocated a full-length index vector
 * (8 * length bytes, ~17 GB for 2^31 elements) only to return n indices,
 * and base::order(..., decreasing = TRUE) errors on long vectors. The
 * selection below keeps instead a heap of the n best elements: memory is
 * O(n) (one (value, index) entry plus the returned index, per request).
 *
 * The output matches order(vec, decreasing = dcr, na.last = TRUE)[1:n]:
 * ties keep index order, missing values (NA_INTEGER for integers, NA or NaN
 * for doubles) are placed last in index order, and indices are returned as
 * double, since an integer vector cannot address the whole input. For parity
 * with the replaced radix path, 'hasna' plays no role here: missing values
 * are always placed last regardless of it.
 */

typedef struct {
  double   val;  /* element value; integer values are exact as doubles */
  R_xlen_t idx;  /* 0-based index into vec */
  bool     na;   /* TRUE when the element is missing */
} tnEntry;

/* TRUE if a comes before b in order(vec, decreasing = dcr, na.last = TRUE):
 * non-missing values precede missing ones (which are placed last), missing
 * values among themselves keep index order, and non-missing values are
 * ordered by 'decreasing' with ties keeping index order (stable, like
 * radix order(); -0.0 and 0.0 compare equal, and are both non-missing).
 */
static bool tnBefore(const tnEntry *restrict a, const tnEntry *restrict b, const bool dcr, const bool nalast) {
  if (nalast && a->na != b->na) {
    return b->na;                      /* b missing and a not -> a first */
  }
  if (nalast && a->na) {
    return a->idx < b->idx;            /* missing entries keep index order */
  }
  if (a->val != b->val) {
    return dcr ? a->val > b->val : a->val < b->val;
  }
  return a->idx < b->idx;              /* ties keep index order */
}

/* Selection heap invariant: every child ranks before its parent, so the
 * root holds the entry that ranks LAST in the final order: the element
 * evicted when a better candidate arrives. 'hsize' is the current heap size.
 */
static void tnEvictSiftDown(tnEntry *restrict h, const R_xlen_t hsize, R_xlen_t i, const bool dcr, const bool nalast) {
  for (;;) {
    const R_xlen_t l = 2 * i + 1;
    if (l >= hsize) {
      break;
    }
    const R_xlen_t r = l + 1;
    /* the child that ranks last: r ranks after l exactly when l ranks before r */
    R_xlen_t c = (r < hsize && tnBefore(h + l, h + r, dcr, nalast)) ? r : l;
    if (tnBefore(h + c, h + i, dcr, nalast)) {
      /* the last-ranked child ranks before the parent: parent already holds the worst spot */
      break;
    }
    const tnEntry t = h[i];
    h[i] = h[c];
    h[c] = t;
    i = c;
  }
}

/* Same elements are read through a data pointer when one is available; a
 * NULL pointer (unmaterialized ALTREP vector) falls back to element-wise
 * access, which compact integer and double sequences serve O(1) each
 * without materializing the vector.
 */
#define TN_INT_AT(p, v, i) ((p) ? (p)[i] : INTEGER_ELT(v, i))
#define TN_REAL_AT(p, v, i) ((p) ? (p)[i] : REAL_ELT(v, i))

static SEXP topnRadix(SEXP vec, const int len0, const bool dcr);

/* Scan loops for topnLong, instantiated per (accessor, direction, nalast)
   so the hot loop is a plain compare against a cached root value, like the
   old scan. Heap indices are all < i, so a candidate beats the root only on
   value (ties keep the earlier index); the full comparator runs only inside
   the sift on replacement. Adversarial (reverse-ordered) input replaces
   often; bail to the radix path then, as the old scan did. */
#define TN_SCAN_INT(AT, DCR, NALAST) do { \
  int root_int = (int) h[0].val; \
  bool root_na = (NALAST) && h[0].na; \
  for (i = len0; i < len1; ++i) { \
    const int v = AT; \
    if ((NALAST) && v == NA_INTEGER) continue; \
    if (DCR ? v > root_int : ((NALAST && root_na) || v < root_int)) { \
      h[0] = (tnEntry) {.val = (double) v, .idx = i, .na = (v == NA_INTEGER)}; \
      tnEvictSiftDown(h, len0, 0, dcr, nalast); \
      root_int = (int) h[0].val; \
      root_na = (NALAST) && h[0].na; \
      if (len1 <= INT_MAX && len0 > 64 && ++replacements > len1 / 8) { \
        return topnRadix(vec, (int) len0, dcr); \
      } \
    } \
  } \
} while (0)
#define TN_SCAN_REAL(AT, DCR, NALAST) do { \
  double root_val = h[0].val; \
  bool root_na = (NALAST) && h[0].na; \
  for (i = len0; i < len1; ++i) { \
    const double v = AT; \
    if ((NALAST) && ISNAN(v)) continue; \
    if ((NALAST && root_na) || (DCR ? v > root_val : v < root_val)) { \
      h[0] = (tnEntry) {.val = v, .idx = i, .na = ISNAN(v)}; \
      tnEvictSiftDown(h, len0, 0, dcr, nalast); \
      root_val = h[0].val; \
      root_na = (NALAST) && h[0].na; \
      if (len1 <= INT_MAX && len0 > 64 && ++replacements > len1 / 8) { \
        return topnRadix(vec, (int) len0, dcr); \
      } \
    } \
  } \
} while (0)


static SEXP topnLong(SEXP vec, const R_xlen_t len0, const bool dcr, const bool nalast) {
  const R_xlen_t len1 = xlength(vec);
  const SEXPTYPE tvec = UTYPEOF(vec);
  tnEntry *restrict h = (tnEntry*)R_alloc((size_t)len0, sizeof(tnEntry));
  const int *restrict pint = NULL;
  const double *restrict pdbl = NULL;
  if (tvec == INTSXP) {
    pint = INTEGER_OR_NULL(vec);
  } else {
    pdbl = REAL_OR_NULL(vec);
  }
  /* fill: the first len0 elements enter the heap one by one */
  R_xlen_t i;
  if (tvec == INTSXP) {
    for (i = 0; i < len0; ++i) {
      const int v = TN_INT_AT(pint, vec, i);
      h[i].val = (double)v;
      h[i].idx = i;
      h[i].na = v == NA_INTEGER;
    }
  } else {
    for (i = 0; i < len0; ++i) {
      const double v = TN_REAL_AT(pdbl, vec, i);
      h[i].val = v;
      h[i].idx = i;
      h[i].na = ISNAN(v);  /* covers NA_real_ and NaN, as in order() */
    }
  }
  for (R_xlen_t k = len0 / 2; k-- > 0; ) {
    tnEvictSiftDown(h, len0, k, dcr, nalast);
  }
  R_xlen_t replacements = 0;
  if (tvec == INTSXP) {
    if (pint) {
      if (nalast) { if (dcr) TN_SCAN_INT(pint[i], true, true); else TN_SCAN_INT(pint[i], false, true); }
      else        { if (dcr) TN_SCAN_INT(pint[i], true, false); else TN_SCAN_INT(pint[i], false, false); }
    } else {
      if (nalast) { if (dcr) TN_SCAN_INT(INTEGER_ELT(vec, i), true, true); else TN_SCAN_INT(INTEGER_ELT(vec, i), false, true); }
      else        { if (dcr) TN_SCAN_INT(INTEGER_ELT(vec, i), true, false); else TN_SCAN_INT(INTEGER_ELT(vec, i), false, false); }
    }
  } else {
    if (pdbl) {
      if (nalast) { if (dcr) TN_SCAN_REAL(pdbl[i], true, true); else TN_SCAN_REAL(pdbl[i], false, true); }
      else        { if (dcr) TN_SCAN_REAL(pdbl[i], true, false); else TN_SCAN_REAL(pdbl[i], false, false); }
    } else {
      if (nalast) { if (dcr) TN_SCAN_REAL(REAL_ELT(vec, i), true, true); else TN_SCAN_REAL(REAL_ELT(vec, i), false, true); }
      else        { if (dcr) TN_SCAN_REAL(REAL_ELT(vec, i), true, false); else TN_SCAN_REAL(REAL_ELT(vec, i), false, false); }
    }
  }
  /* the heap already has the root-first 'worst' order, so a plain heapsort
   * with the same comparator orders all winners best-first in place */
  for (R_xlen_t e = len0 - 1; e > 0; --e) {
    const tnEntry t = h[0];
    h[0] = h[e];
    h[e] = t;
    tnEvictSiftDown(h, e, 0, dcr, nalast);
  }
  if (len1 <= INT_MAX) {
    SEXP ans = PROTECT(allocVector(INTSXP, len0));
    int *restrict pans = INTEGER(ans);
    for (i = 0; i < len0; ++i) {
      pans[i] = (int) (h[i].idx + 1);
    }
    UNPROTECT(1);
    return ans;
  }
  SEXP ans = PROTECT(allocVector(REALSXP, len0));
  double *restrict pans = REAL(ans);
  for (i = 0; i < len0; ++i) {
    pans[i] = (double)(h[i].idx + 1);
  }
  UNPROTECT(1);
  return ans;
}

static SEXP topnRadix(SEXP vec, const int len0, const bool dcr) {
  SEXP prem = PROTECT(callToOrder(vec, "radix", dcr, TRUE));
  if (UTYPEOF(prem) != INTSXP || XLENGTH(prem) < len0) {
    UNPROTECT(1);
    error("order() returned fewer indices than requested; xtfrm() must preserve length.");
  }
  SEXP ans = PROTECT(allocVector(INTSXP, len0));
  memcpy(INTEGER(ans), INTEGER(prem), len0 *sizeof(int));
  UNPROTECT(2);
  return ans;
}



SEXP topnR(SEXP vec, SEXP n, SEXP dec, SEXP hasna, SEXP env) {
  (void) env; // kept for the registered C API; internal calls use the base namespace
  const R_xlen_t len1 = xlength(vec);
  if (isS4(vec)) {
    error("S4 class objects are not supported.");
  }
  if (xlength(n) != 1) {
    error("Argument 'n' must be length 1.");
  }
  if (len1 == 0) {
    SEXP ans = PROTECT(allocVector(INTSXP, 0));
    UNPROTECT(1);
    return ans;
  }
  int len0 = asInteger(n);
  if (len0 > len1) {
    warning("'n' is larger than length of 'vec'. 'n' will be set to length of 'vec'.");
    len0 = (int)len1;
  }
  if (len0 < 1) {
    error("Please enter a positive integer larger or equal to 1.");
  }
  if (!IS_BOOL(dec)) {
    error("Argument 'decreasing' must be TRUE or FALSE and length 1.");
  }
  if (!IS_BOOL(hasna)) {
    error("Argument 'hasna' must be TRUE or FALSE and length 1.");
  }
  const bool dcr = asLogical(dec);
  SEXPTYPE tvec = UTYPEOF(vec);
  bool vhasna = asLogical(hasna);
  // Classed vectors must follow order()/xtfrm on every path, including the
  // long-vector heap below. Apply xtfrm once and keep the fast selector: for
  // identity methods (Date, POSIXct, factor) this avoids sorting the whole
  // vector just to return a few indices, and it still matches order() for
  // custom classes.
  int nprotect = 0;
  if (getAttrib(vec, R_ClassSymbol) != R_NilValue &&
      (tvec == INTSXP || tvec == REALSXP)) {
    // Base namespace lookup avoids shadowing; its parent is the global
    // environment, so methods are dispatched exactly as order() finds them.
    SEXP call = PROTECT(lang2(install("xtfrm"), vec));
    SEXP xf = PROTECT(eval(call, R_BaseNamespace));
    const bool wrong_len = XLENGTH(xf) != len1;
    const bool numeric = UTYPEOF(xf) == INTSXP || UTYPEOF(xf) == REALSXP;
    if (wrong_len || (!numeric && len1 > INT_MAX)) {
      UNPROTECT(2);
      if (len1 > INT_MAX) {
        error("Classed long vectors are not supported by 'topn()'.");
      }
      error("xtfrm() must return a vector with the same length as 'vec'.");
    }
    // The xtfrm result is the sort key. Drop its class on a shallow copy so
    // the radix fallback does not apply xtfrm a second time.
    if (getAttrib(xf, R_ClassSymbol) != R_NilValue) {
      SEXP plain = PROTECT(shallow_duplicate(xf));
      setAttrib(plain, R_ClassSymbol, R_NilValue);
      xf = plain;
      nprotect = 3;
    } else {
      nprotect = 2;
    }
    if (numeric) {
      vec = xf;
      tvec = UTYPEOF(vec);
      vhasna = true; // order() always places missing values last
    } else {
      // Pass the key itself: order() would otherwise apply xtfrm a second time.
      SEXP ans = topnRadix(xf, len0, dcr);
      UNPROTECT(nprotect);
      return ans;
    }
  }
  // len1 > INT_MAX: ans is INTSXP and cannot hold indices into a long vector;
  // the bounded-heap selection below returns double indices like base::order()
  // with missing values last (order(na.last = TRUE) semantics) and uses memory
  // proportional to n instead of a full-length order() index (~8*len1 bytes,
  // ~17 GB for 2^31 elements) (#83). Unlike order(), it also supports
  // decreasing = TRUE, which errors on long vectors in base R.
  if (len1 > INT_MAX && (tvec == INTSXP || tvec == REALSXP)) {
    // only exercised by KIT_TEST_LONG_VECTOR: the heap scan is O(len1)
    SEXP ans = topnLong(vec, len0, dcr, true); // # nocov
    UNPROTECT(nprotect); // # nocov
    return ans; // # nocov
  }
  if ( ((len0 > 2000 && !vhasna) || (len0 > 1500 && vhasna)) && (tvec == INTSXP || tvec == REALSXP)) {
    SEXP ans = topnRadix(vec, len0, dcr);
    UNPROTECT(nprotect);
    return ans;
  }
  if (tvec != INTSXP && tvec != REALSXP) {
    error("Type %s is not supported.", type2char(tvec));
  }
  SEXP ans = topnLong(vec, len0, dcr, vhasna);
  UNPROTECT(nprotect);
  return ans;
}
