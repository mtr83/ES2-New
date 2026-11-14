# DTS object-stream framing

The parser recognizes the outer object stream used by the observed `.DTS`
resources and validates the supported TSShape structure inherited by both
`TSShape` and `ANShape` roots. For ANShape roots, it also decodes the observed
ANAnimList sequence, transition, pose, default-pose, and relation records.

Each root and nested object has an eight-byte little-endian header followed by
its class body:

| Relative offset | Type | Field |
|---|---|---|
| `0x00` | `uint32` | Class tag |
| `0x04` | `uint32` | Body byte length, excluding this header |
| `0x08` | variable | Opaque class-specific body |

After each body, the stream advances to the next even byte boundary. The
top-level parser recognizes root tag `0x00140008` as `TSShape` and
`0x001e0003` as `ANShape`; other root classes are rejected. Each indexed
record exposes its class tag, body length, and offsets into the input span.
It does not own or copy the body bytes.

## TSShape subset

The TSShape validator checks the inherited 12-byte part prefix, a count of
nested part objects, then transform and sequence counts. It requires the
sequence-length words and 32-byte transform records to consume the remainder
of the TSShape portion exactly. For `ANShape`, the same structure is followed
by an `ANAnimList` object header whose tag, declared body length, alignment,
and enclosing boundary are checked.

Supported nested part records are `TSPartList`, `TSCellAnimPart`,
`TSDetailPart`, `TSBSPPart`, `TSBitmapPart`, and `TSGroup`. Group geometry
arrays and their polygon records are size-bounded; point indices, polygon
point/surface references, and corner spans are checked against the owning
group. Unsupported part and polygon tags, malformed lengths, and trailing
data are rejected. Alignment bytes are consumed but their values are not
interpreted. The result retains signed 16-bit points, point-index lists,
four-byte surface records, and polygon fields for every group, rather than
only reporting aggregate counts.

The shape summary also retains sequence-length words, fixed-width 32-byte
transform records, and each BSP part's 14-byte node records plus its parallel
16-bit words. These values are exposed as raw records only; field meanings,
cross-references, and coordinate conventions are not inferred.

The parser imposes limits of 65,536 nested objects and 128 levels of nesting.
Geometry dimensions are stored as 16-bit counts and are bounded by their
containing object lengths.

## ANAnimList subset

The list body stores a 16-bit sequence count and that many nested
`ANSequence` (`0x001e0001`) or `ANCyclicSequence` (`0x001e0004`) objects,
followed by counted transition, pose, default-pose, and relation arrays.
Sequence bodies contain tick, priority, ground-movement value, frame count,
six-byte frame records, part slots, and frame-major signed pose indices.
Transitions are eight-byte records; poses are six 16-bit values (three
rotation words and three signed translation words); defaults are signed pose
indices; relations are signed parent/destination transform-slot pairs.
Sequence ticks, priorities, and frame timing values are retained as unsigned
words; their time units and playback scheduling are not inferred.

The parser checks all record extents, sequence pose references, default pose
references, transition destination sequence/frame references, unique relation
destinations, and that non-root relation parents appeared earlier. Rotation
words and transition ground-movement words are preserved without assigning
additional meaning. Transition destinations are checked against the declared
sequence/frame tables, while transition ground-movement words are not
restricted to sequence ground-movement values. One frame in the corpus
advertises a transition range past the declared transition table
(`APOCA.DTS`); the frame's raw start/count are preserved instead of rejecting
the otherwise structurally complete resource.

## Verified scope and limitations

The parser was validated against all 55 local `.DTS` members in
`SIMVOL0.VOL`. These contain 479 concatenated root objects: 327 `TSShape`
roots and 152 `ANShape` roots. All roots passed header and TSShape structure
validation, and each ANAnimList was parsed. The parsed geometry covers 12,086
part objects, 110,460 points, 156,207 vertex indices, and 39,817 polygons.
The animation resources contain 432 sequences, 2,446 frames, 989 transitions,
13,291 poses, 1,598 defaults, and 1,485 relations. Generated fixtures cover
empty and nested shapes, retained geometry and opaque records, group references,
both root tags, animation records/references, list boundaries, concatenated
objects, odd-body alignment, truncation, and unsupported tags. The added
sequence-length and transform tables contained 1,484 words and zero transform
records in this corpus. Its 433 BSP parts contained 3,326 nodes.

This is not a full DTS model parser or renderer. The parser retains BSP node
and transform bytes but does not yet decode their fields, graph links, or
coordinate conventions. Texture/material mapping and rendering behavior also
remain unimplemented. Surface bytes are preserved but their fields are not
interpreted. Frame transition spans are not enforced due to the documented
corpus exception; scheduling, interpolation, and ground-motion semantics
remain unverified.
