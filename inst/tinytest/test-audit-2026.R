# Regression tests for the 2026 audit fixes.
# Keep these cases next to the public functions they protect.

sys.source("helper-kit.R", envir = environment())
set.seed(20261202)

make_invalid_logical <- function(v) {
  con <- rawConnection(raw(0), "wb")
  writeBin(as.integer(v), con, size = 4)
  bytes <- rawConnectionValue(con)
  close(con)
  con <- rawConnection(bytes, "rb")
  x <- readBin(con, "logical", length(v), size = 4)
  close(con)
  x
}

# --- data-frame columns ----------------------------------------------------

df_matrix <- data.frame(a = I(matrix(1:4, 2)), b = c("x", "y"))
expect_error(funique(df_matrix), pattern = "matrix columns are not supported", fixed = TRUE)
expect_error(fduplicated(df_matrix), pattern = "matrix columns are not supported", fixed = TRUE)
expect_error(uniqLen(df_matrix), pattern = "matrix columns are not supported", fixed = TRUE)
expect_error(countOccur(df_matrix), pattern = "matrix columns are not supported", fixed = TRUE)

df_bad_length <- structure(list(a = 1:3, b = 1:2),
                           class = "data.frame", row.names = 1:2)
expect_error(funique(df_bad_length), pattern = "has length", fixed = TRUE)
expect_error(fduplicated(df_bad_length), pattern = "has length", fixed = TRUE)
expect_error(uniqLen(df_bad_length), pattern = "has length", fixed = TRUE)
expect_error(countOccur(df_bad_length), pattern = "has length", fixed = TRUE)

expect_error(funique(data.frame(x = I(list(1, 2)))),
             pattern = "list and raw columns are not supported", fixed = TRUE)
expect_error(funique(data.frame(x = as.raw(1:2))),
             pattern = "list and raw columns are not supported", fixed = TRUE)

# --- psort byte 0xFF and complex fallback ----------------------------------

ff <- rawToChar(as.raw(0xff))
Encoding(ff) <- "latin1"
byte_x <- c(ff, "a", rawToChar(as.raw(c(0xff, 0x62))))
expect_identical(psort(byte_x), sort(byte_x, method = "radix"))
expect_identical(psort(byte_x, decreasing = TRUE),
                 sort(byte_x, decreasing = TRUE, method = "radix"))

set.seed(1)
for (i in 1:100) {
  n <- sample(0:20, 1)
  x <- vapply(seq_len(n), function(k) {
    s <- rawToChar(as.raw(sample(1:255, sample(0:4, 1), TRUE)))
    Encoding(s) <- "latin1"
    s
  }, character(1))
  expect_identical(psort(x), sort(x, method = "radix"), info = paste("psort-bytes", i))
}

expect_identical(psort(c(2 + 1i, 1 + 2i)), sort(c(2 + 1i, 1 + 2i)))

# --- invalid logical codes -------------------------------------------------

bad_lgl <- make_invalid_logical(c(0L, 4L, NA_integer_, 1L, 4L))
# Invalid codes are folded into the NA slot instead of being used as indices.
expect_identical(fduplicated(bad_lgl), c(FALSE, FALSE, TRUE, FALSE, TRUE))
expect_identical(funique(bad_lgl), c(FALSE, NA, TRUE))
expect_identical(uniqLen(bad_lgl), 3L)
expect_identical(countOccur(bad_lgl)$Variable, c(FALSE, NA, TRUE))
expect_identical(countOccur(bad_lgl)$Count, c(1L, 3L, 1L))

# --- iif input ownership and promotion -------------------------------------

a <- factor("a", levels = c("a", "b"))
b <- factor("b", levels = c("b", "a"))
expect_error(iif(c(TRUE, FALSE), a, b, tprom = TRUE),
             pattern = "levels are different", fixed = TRUE)
expect_identical(levels(b), c("b", "a"))

na <- 1L
invisible(iif(c(TRUE, NA), factor("a", levels = c("a", "b")),
              factor("a", levels = c("a", "b")), na = na, tprom = TRUE))
expect_identical(class(na), "integer")

promoted_factor <- iif(c(TRUE, FALSE), factor(c("a", "b")), c(1.5, 2.5), tprom = TRUE)
expect_identical(promoted_factor, c(1, 2.5))
expect_null(attr(promoted_factor, "class"))

promoted_date <- iif(c(TRUE, FALSE), as.Date("2020-01-01"), c("x", "y"), tprom = TRUE)
expect_identical(promoted_date, c("18262", "y"))
expect_null(attr(promoted_date, "class"))

promoted_complex <- psum(as.Date("2020-01-01"), 1 + 2i)
expect_identical(promoted_complex, 18263 + 2i)
expect_null(attr(promoted_complex, "class"))

promoted_complex2 <- pprod(as.Date("2020-01-01"), 1 + 2i)
expect_identical(promoted_complex2, as.complex(18262) * (1 + 2i))
expect_null(attr(promoted_complex2, "class"))

# --- numerical edge behaviour ---------------------------------------------

expect_identical(psum(Inf, -Inf, NA_real_), NaN)
expect_identical(psum(NaN, NA_real_), NaN)
expect_identical(psum(NA_real_, NaN), NA_real_)
expect_identical(pprod(0, Inf, NA_real_), NaN)
expect_identical(pprod(NaN, NA_real_), NaN)
expect_identical(pmean(Inf, -Inf, NA_real_), NaN)
expect_identical(1 / psum(-0), Inf)
expect_identical(1 / pmean(-0, -0), Inf)
expect_identical(1 / pprod(-0, -0, -0), -Inf)

# --- fpos first-match allocation path --------------------------------------

expect_identical(fpos(1L, 1:10, all = FALSE), 1L)
expect_null(fpos(99L, 1:10, all = FALSE))
expect_identical(fpos(1:2, 1:10, all = FALSE, overlap = FALSE), 1L)

# --- attribute preservation -------------------------------------------------

expect_identical(names(nif(c(TRUE, FALSE), c(a = 1, b = 2), default = 0)), c("a", "b"))
expect_identical(dim(iif(matrix(c(TRUE, FALSE, TRUE, FALSE), 2), 1L, 0L)), c(2L, 2L))
expect_identical(names(fpmin(c(a = 1L, b = 2L), c(1.5, 2.5))), c("a", "b"))
expect_identical(dim(prange(matrix(c(1L, 2L, 3L, 4L), 2),
                            matrix(c(4L, 3L, 2L, 1L), 2))), c(2L, 2L))

matrix_named <- matrix(1:4, 2, dimnames = list(c("r1", "r2"), c("c1", "c2")))
expect_identical(dimnames(funique(matrix_named)), dimnames(matrix_named))

# --- count() missing values -------------------------------------------------

expect_identical(count(c(1L, NA_integer_), NA_integer_), 0L)
expect_identical(count(c(TRUE, NA), NA), 0L)
expect_identical(count(c(1, NA_real_), NA_real_), 0L)
expect_identical(count(c(1 + 1i, NA_complex_), NA_complex_), 0L)
expect_identical(count(c("a", NA_character_), NA_character_), 0L)

# --- zero-column matrices ---------------------------------------------------

m0 <- matrix(integer(0), 7, 0)
expect_identical(uniqLen(m0), 0L)
expect_identical(fduplicated(m0), logical(0))
expect_identical(dim(funique(m0)), c(0L, 0L))

# --- pfirst read-only write and NULL outputs -------------------------------

expect_identical(pfirst(list(1L, NULL), list(NULL, 2L)), list(1L, 2L))
expect_error(nif(TRUE, NULL), pattern = "Type NULL is not supported", fixed = TRUE)
expect_error(iif(logical(0), NULL, NULL), pattern = "Type NULL (argument 'yes') is not supported", fixed = TRUE)

# --- POSIX shared-memory permissions (Linux only) --------------------------

if (.Platform$OS.type != "windows" && dir.exists("/dev/shm")) {
  map <- paste0("/kit-audit-", Sys.getpid())
  h <- tryCatch(shareData(1:3, map), error = function(e) NULL)
  if (!is.null(h)) {
    path <- file.path("/dev/shm", sub("^/", "", map))
    if (file.exists(path)) {
      old <- Sys.chmod(path, "0666")
      if (isTRUE(old)) {
        expect_error(getData(map), pattern = "group/other permissions", fixed = TRUE)
      }
    }
    clearData(h)
  }
}

