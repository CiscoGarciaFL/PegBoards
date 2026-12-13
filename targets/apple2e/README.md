# Apple IIe Target

This directory is reserved for the Apple IIe implementation of Peg Boards.
It will contain only Apple IIe-specific source, native assets, build tools, and
generated output.

The implementation will consume the canonical board catalog from
`../../boards/`, the portable gameplay contract from `../../shared/runtime/`,
and shared source artwork from `../../assets/source/`. No Apple-specific screen
coordinates, graphics encodings, or build settings belong in the shared board
definitions.

`display_profiles/text40.json` establishes the provisional Apple IIe display
contract used for early board-fit comparisons. Native art encoding and compiler
details remain explicitly provisional until the Apple target implementation is
started.
