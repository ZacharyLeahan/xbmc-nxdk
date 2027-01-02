# Independently test pushed-back bytes

[Review standard](README.md)

| Field | Value |
| --- | --- |
| Checked | 2027-01-02 |
| Owner | XboxDev/nxdk-pdclib |
| PR | https://github.com/XboxDev/nxdk-pdclib/pull/64 |
| Parent SDK | 112f0f4a52076a6db1f8f67c6ca7b118cc9341e9 |
| Base | 9d257524e20e3e1ac90163b37f07702053e36321 |
| Candidate | 60e7b815cc9768afea1136758e563d792e3f6cba |
| Claim | Check whether fread consumes a substituted ungetc byte first. |
| Credit | kooscode authored PR #64. Our independent run is pending. |
| Protocol | On the same retail console, read one byte, push a different byte, then read small and large blocks on stock and the PR. Compare bytes, element count and file position. Include an unmodified read. |
| Next | Build the probe, verify the parent and component pins, and report correctness separately from speed. |
