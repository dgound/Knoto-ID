Planar pass-move exterior-marker regressions (December 12, 2026)

Unmodified 25-vertex uniform-random open curves from the R35 analysis.
Knoto-ID 2.1.0 at 25bc67c aborted on both isolated directions with:
  std::logic_error: In-place pass: lost exterior marker

chain_93.xyz: seed 1034193403
  projection (-0.37236795004120277, 0.07641441922312955, 0.9249340226831881)
  SHA256 9ae6ca35f056f6fb322a97c998a4afbbb1e60c6271efb4474da9f9ed44a6d266
  no-pass loop arrow: -A^(-16)+A^(-12)+A^(-4)
chain_398.xyz: seed 2573540174
  projection (-0.0679622364016421, 0.5525832317391631, -0.8306821933952779)
  SHA256 6d2d07ee4cc3293be9e4f98c55770a5162c9e16bcb487b14a339276551a850aa
  no-pass loop arrow: 1

Original options: --closure-method=open --planar --arrow-polynomial
  --pass-moves --timeout=1 --polynomial-method=auto --names-db=internal
  with the indicated seed and projection; default 3D and RIII simplification.

After a protected pass, a local RII bigon cancellation removes the entire
old exterior boundary (a monogon at one of the removed crossings).
RII merges the faces opposite the bigon; the exterior marker must transfer
to a surviving dart of the other merging face. The bigon itself remains
forbidden when it is exterior.

ExteriorMarkerTest.cpp checks raw and frontier-selected simplification in
both orientations, per-mutation topology audits, loop bracket, loop arrow,
DBC, and unchanged RNG restoration. The Python test replays both original
single-projection failures through the public bindings.
