# Manual benchmark for topn()'s scan/radix boundary. Not part of the test suite.
#
# Usage: Rscript tools/benchmark-topn.R [library] [label] [n]
#   library  optional library path to load kit from (e.g. a baseline install)
#   label    free-form label printed in every row (default "current")
#   n        length of the integer vectors (default 2e7)
#
# random_dbl_2m_n1500_hasna is the #115 cliff: n = 1500 sits just below the
# radix cutoff, and the expected scan work is just over 8 * length, so an 8x
# budget forced a full radix sort (a full-length index and ~5x the time).

args <- commandArgs(trailingOnly = TRUE)
if (length(args) > 3L) stop("Usage: Rscript tools/benchmark-topn.R [library] [label] [n]")
if (length(args) >= 1L && nzchar(args[[1]])) .libPaths(c(args[[1]], .libPaths()))
label <- if (length(args) >= 2L) args[[2]] else "current"
n <- if (length(args) >= 3L) as.numeric(args[[3]]) else 20000000L
library(kit)
options(kit.nThread = 1L)

bench <- function(f, reps = 5L) {
  invisible(f())
  times <- numeric(reps)
  for (i in seq_len(reps)) {
    invisible(gc())
    start <- proc.time()[["elapsed"]]
    f()
    times[[i]] <- proc.time()[["elapsed"]] - start
  }
  unname(times)
}

summarize <- function(name, f, reps = 5L) {
  times <- bench(f, reps)
  q <- unname(quantile(times, probs = c(0.25, 0.5, 0.75), names = FALSE))
  cat(sprintf("%s\t%s\tmedian\t%.6f\tq1\t%.6f\tq3\t%.6f\tmin\t%.6f\n",
              label, name, q[[2]], q[[1]], q[[3]], min(times)))
}

asc <- seq_len(n)
desc <- rev(asc)
ascd <- as.numeric(asc)
set.seed(74L)
rnd <- sample.int(n)
set.seed(115L)
rnd2m <- rnorm(2000000L)

cat(sprintf("# R\t%s\tplatform\t%s\tpackage\t%s\tlabel\t%s\tn\t%.0f\n",
            R.version.string, R.version$platform,
            as.character(packageVersion("kit")), label, n))

# Ordered opposite to the requested direction: the former O(n * len0) case.
summarize("asc_n6", function() topn(asc, 6L, TRUE, FALSE))
summarize("asc_n1500", function() topn(asc, 1500L, TRUE, FALSE), reps = 3L)
summarize("asc_n2001", function() topn(asc, 2001L, TRUE, FALSE), reps = 3L)
summarize("desc_n2000", function() topn(desc, 2000L, FALSE, FALSE), reps = 3L)
summarize("asc_dbl_n1500", function() topn(ascd, 1500L, TRUE, TRUE), reps = 3L)
summarize("desc_dbl_n2000", function() topn(rev(ascd), 2000L, FALSE, TRUE), reps = 3L)

# Random input: must stay on the linear fast path.
summarize("random_n6", function() topn(rnd, 6L, TRUE, FALSE))
summarize("random_n1500", function() topn(rnd, 1500L, TRUE, FALSE))
summarize("random_n2000", function() topn(rnd, 2000L, TRUE, FALSE))

# #115: random doubles with missing values at the scan/radix boundary.
summarize("random_dbl_2m_n1500_hasna",
          function() topn(rnd2m, 1500L, TRUE, TRUE))
