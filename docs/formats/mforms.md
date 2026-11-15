# MFORMS.DAT table

The observed member begins with a little-endian `uint16` record count. Each
record is 28 bytes: seven pairs of little-endian signed 16-bit values. The
parser requires the member length to equal `2 + count × 28` and exposes the
pairs as `MformsRawWordPair` values without applying axis, scale, or other
domain assumptions.

## Numeric field map and conversion status

The record array begins at byte offset 2. Record `r` begins at
`2 + 28 × r`; pair `p` begins at `2 + 28 × r + 4 × p`. Each pair contains
signed little-endian words at relative offsets 0 and 2. This layout and
signedness are established; pair axes, fixed-point fraction, and units are
not.

Static inspection of `DBSIM.EXE` shows the loader reading the count and
`count × 28` bytes. A record accessor indexes a record by 28-byte stride and
selects an offset within the record using `4 × secondIndex - 4`. One caller
sign-extends the words at offsets 0, 2, and 4 from that location; the third
word overlaps the next four-byte-strided entry. A shared helper transforms
the first two components with four signed 16-bit values from an object
transform basis, rounds and shifts the accumulated products right by 14, and
adds them to destination x/y. It adds the third component unchanged to
destination z. The 14-bit shift is evidence about that basis-application
calculation only; it does not establish MFORMS word encoding or a world-unit
scale. This establishes a 3D position-delta use in that call path, but not the
table's complete schema, why entries overlap, coordinate units, or
higher-level gameplay meaning. The helper also has callers using different
address lookups, so its behavior is not unique to MFORMS.

In one setup path, a helper visits 20 signed words in an input structure.
For each nonnegative word it resolves an associated pointer and creates a
subobject carrying the parent-structure pointer and that word's sequence
position. The subobject method uses the parent structure's second word as the
MFORMS record index and the sequence position as the accessor's second index;
this occurs on the helper's type-zero branch, and position zero is skipped by
the method's nonzero guard. Other type branches dispatch entries to different
helpers. The field meanings and the role of these objects remain unknown.

The setup input comes from a `0x9c`-byte record read by the loader at
`0x4253d8` from `data\script.dat`. That record supplies the type at offset
`0x28`, the MFORMS record selector at `0x2a`, and the 20-word sequence at
`0x32`. The destination objects are slots in a separate `count * 0x7a` array;
the count used to allocate that array is read by the `0x424308` `mission.var`
loader. This traces the data flow between the two files, but does not establish
their field semantics or the meaning of the sequence entries.

The method address also occurs at offset `+0x28` in a static
function-pointer block. Object-iteration paths dispatch through that slot,
but the specific object instances that resolve the slot to this method and
the meaning of those operations have not been established.

The local loose `DATA/MFORMS.DAT` and `SIMVOL0.VOL:dat/MFORMS.DAT` are both
142 bytes and contain five records. `NAM/MECHS.NAM` is a separate model-name
list used by DBSIM's model-name table loader; its relationship to this
MFORMS table is unverified. Tests use generated fixtures; game assets remain
runtime-only.
