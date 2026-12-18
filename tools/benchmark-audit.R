# Manual benchmark for the 2026 audit fixes.
#
# Usage: Rscript tools/benchmark-audit.R <library> [label] [reps]
#   library  library path containing the kit build to measure
#   label    free-form label printed on every row (default "current")
#   reps     timed repetitions per case (default 7)
#
# Run once for the baseline commit and once for the patched branch, then
# compare the median columns. Each sample runs the function three times and
# divides by three, so sub-millisecond functions are measurable.
#
# This script is deliberately not part of the test suite; it is the evidence
# attached to the pull request.

args <- commandArgs(trailingOnly = TRUE)
if (length(args) < 1L) stop("Usage: Rscript tools/benchmark-audit.R <library> [label] [reps]")
lib <- args[[1]]
label <- if (length(args) >= 2L) args[[2]] else "current"
reps <- if (length(args) >= 3L) as.integer(args[[3]]) else 7L
.libPaths(c(lib, .libPaths())); library(kit)
options(kit.nThread = 1L)
set.seed(42)
n <- 2000000L; ns <- 1000000L
xi <- sample.int(100000L, n, TRUE)
xs <- sample(sprintf("v%07d", 1:100000L), ns, TRUE)
xf <- factor(sample(letters, n, TRUE))
xl <- sample(c(TRUE, FALSE, NA), n, TRUE)
dfi <- data.frame(a = xi, b = sample.int(1000L, n, TRUE))
dfm <- data.frame(a = xi, b = xs, c = xl)
tv <- sample.int(1000000L, 10000000L, TRUE)
m5 <- matrix(rnorm(5L * n), ncol = 5L)
vf <- as.character(sample(letters, ns, TRUE))
vs <- sample(c("a", "b", "c", NA_character_), ns, TRUE)
sw <- sample(1:5, ns, TRUE)
ff <- factor(sample(letters[1:10], ns, TRUE))
bench <- function(name, f) {
  calls <- 3L
  invisible(f())
  times <- numeric(reps)
  for (i in seq_len(reps)) {
    gc(FALSE)
    times[[i]] <- system.time(for (j in seq_len(calls)) f())[["elapsed"]] / calls
  }
  q <- quantile(times, c(0.25, 0.5, 0.75), names = FALSE)
  cat(sprintf("%s\t%s\t%.3f\t%.3f\t%.3f\n", label, name, 1000*q[[2]], 1000*q[[1]], 1000*q[[3]]))
}
bench("funique_int", function() funique(xi))
bench("fduplicated_int", function() fduplicated(xi))
bench("uniqLen_int", function() uniqLen(xi))
bench("funique_logical", function() funique(xl))
bench("fduplicated_logical", function() fduplicated(xl))
bench("uniqLen_logical", function() uniqLen(xl))
bench("funique_factor", function() funique(xf))
bench("funique_string", function() funique(xs))
bench("funique_df_int", function() funique(dfi))
bench("funique_df_mixed", function() funique(dfm))
bench("psort_ascii", function() psort(vs))
bench("psort_utf8", function() psort(xs))
x124 <- paste0(sample(letters, 300000, TRUE), sample(1:1000000, 300000, TRUE))
bench("psort_300k_highcard", function() psort(x124))
bench("topn", function() topn(tv, 6L))
x20 <- as.integer(sample(1:100, 1000000L, TRUE))
psum20 <- function() psum(x20, x20, x20, x20, x20, x20, x20, x20, x20, x20,
                          x20, x20, x20, x20, x20, x20, x20, x20, x20, x20,
                          na.rm = FALSE)
bench("psum_20x1m_int", psum20)
bench("psum", function() psum(m5[,1], m5[,2], m5[,3], m5[,4], m5[,5], na.rm = TRUE))
bench("pmean", function() pmean(m5[,1], m5[,2], m5[,3], m5[,4], m5[,5], na.rm = TRUE))
bench("fpmin", function() fpmin(m5[,1], m5[,2], m5[,3], m5[,4], m5[,5], na.rm = TRUE))
bench("fpmax", function() fpmax(m5[,1], m5[,2], m5[,3], m5[,4], m5[,5], na.rm = TRUE))
bench("pany", function() pany(xl, xl, xl, na.rm = TRUE))
bench("pfirst", function() pfirst(m5[,1], m5[,2], m5[,3]))
bench("count", function() count(xi, 7L))
bench("countOccur", function() countOccur(xi))
bench("iif", function() iif(xl, xi, -xi))
bench("vswitch", function() vswitch(sw, 1:5, 11:15, default = NA_integer_))
bench("nswitch", function() nswitch(sw, 1L, 11L, 2L, 12L, 3L, 13L, 4L, 14L, 5L, 15L, default = NA_integer_))
bench("charToFact", function() charToFact(vf))
bench("fpos", function() fpos(1L, xi, all = TRUE))
bench("fpos_first", function() fpos(1L, xi, all = FALSE))
bench("setlevels", function() { z <- ff; setlevels(z, levels(z)[1], levels(z)[1]) })
