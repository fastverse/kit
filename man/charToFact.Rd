\name{charToFact}
\alias{charToFact}
\title{Convert Character Vector to Factor}
\description{
  Similar to \code{base::as.factor}, but much faster and only for converting
  a character vector to a factor.
}
\usage{
charToFact(x, decreasing=FALSE, addNA=TRUE,
           nThread=getOption("kit.nThread"), checkEnc=FALSE)
}
\arguments{
  \item{x}{A character vector.}
  \item{decreasing}{Logical. If \code{TRUE}, order levels in decreasing order.
  Default is \code{FALSE}.}
  \item{addNA}{Logical. If \code{TRUE} (default), keep an \code{NA} present
  in \code{x} as a level of the output. If \code{x} has no \code{NA}, no
  \code{NA} level is added.}
  \item{nThread}{Integer. Number of threads to use. Default is
  \code{getOption("kit.nThread")}.}
  \item{checkEnc}{Logical. If \code{FALSE} (default), strings are compared
  by their internal representation; this is the fast path and assumes one
  encoding. Set \code{TRUE} to treat the same text stored as latin1 and
  UTF-8 as equal, at the cost of one linear encoding scan.}
}
\details{
  Levels are sorted in the session locale. For non-ASCII text, the level order
  can therefore differ between operating systems and locales. If you need a
  fixed order, set the levels yourself with \code{factor(x, levels = ...)}.

  With \code{addNA = TRUE} (default), an \code{NA} present in \code{x} is
  kept as a level, unlike \code{as.factor()}, which drops \code{NA} levels.
  If \code{x} has no \code{NA}, the result has no \code{NA} level; this makes
  \code{charToFact(x)} identical to \code{as.factor(x)} for that case.
}
\value{
  A factor with the same length as \code{x}.
}
\examples{
x = c("b","A","B","a","\xe4","a")
Encoding(x) = "latin1"
identical(charToFact(x), as.factor(x))
identical(charToFact(c("a","b",NA,"a")), addNA(as.factor(c("a","b",NA,"a"))))
identical(charToFact(c("a","b",NA,"a"), addNA=FALSE), as.factor(c("a","b",NA,"a")))

# Benchmarks
# ----------
# x = sample(letters,3e7,TRUE)
# microbenchmark::microbenchmark(
#   kit=kit::charToFact(x,nThread = 1L),
#   base=as.factor(x),
#   times = 5L
# )
# Unit: milliseconds
# expr  min   lq   mean  median   uq  max neval
# kit   188  190    196     194  200  208     5
# base 1402 1403   1455    1414 1420 1637     5
}
