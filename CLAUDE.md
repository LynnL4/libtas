# Working on libtas

Read README.md and CONTRIBUTING.md for the current build, tests and node
contract. Maintain the stream-first architecture. Keep DSP kernels portable
and integer based, state per stream and memory allocation outside the frame
loop. Treat ring ingestion and filesystem writes as platform boundaries.

Run the host and Zephyr checks for affected targets. Use Valgrind on host
tests when changing memory ownership. Keep generated files out of source
distributions. The build uses system codec packages on hosts and
application-provided backends on Zephyr.
