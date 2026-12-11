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
the first two components with a 2x2 signed 16-bit basis. For input `(x, y)`,
the first output accumulates `basis[0] * x + basis[2] * y`; the second
accumulates `basis[1] * x + basis[3] * y`, where basis words are read at byte
offsets 0, 2, 4, and 6 (the first output uses offsets 0 and 4). Each 64-bit
accumulated sum has `0x2000` added before the signed right shift by 14.
Those outputs are added to destination x/y, while the third MFORMS component
is added unchanged to destination z. This establishes the basis's Q14
arithmetic in this call path, not MFORMS word encoding, axes, or world-unit
scale. It confirms 3D position-delta use, but not the table's complete schema,
why entries overlap, or higher-level gameplay meaning. The helper also has
callers using different address lookups, so its behavior is not unique to
MFORMS.

In one setup path, a helper visits 20 signed words in an input structure.
For each nonnegative word it resolves an associated pointer and creates a
subobject carrying the parent-structure pointer and that word's sequence
position. The subobject method uses the parent structure's second word as the
MFORMS record index and the sequence position as the accessor's second index;
this occurs on the helper's type-zero branch, and position zero is skipped by
the method's nonzero guard. Other type branches dispatch entries to different
helpers. The field meanings and the role of these objects remain unknown.
The type-zero branch resolves entries from a collection initialized with
`0x36a`-byte elements and an eight-byte list-node prefix. The pool separates
free elements from active elements, and the indexed resolver returns an active
element after the prefix. Constructor `0x415bb0` assigns vptr `0x49a282` to
these elements.

The setup input comes from a `0x9c`-byte record read by the loader at
`0x4253d8` from the literal path `data\script`. The tape recorder separately
lists `data\script.dat`; whether the playback/resource layer aliases these
names is not established. The record supplies the type at offset
`0x28`, the MFORMS record selector at `0x2a`, and the 20-word sequence at
`0x32`. The destination objects are slots in a separate `count * 0x7a` array;
the count used to allocate that array is read from the `data\script` stream
by setup routine `0x424308`. That routine separately loads a fixed 2,000-byte
`mission.var` block before opening the script stream. This traces the data
flow between the two files, but does not establish their field semantics or
the meaning of the sequence entries.

At DATA VA `0x49a282`, method-table slot `+0x78` contains `0x417898`.
Constructor `0x415bb0` first installs `0x49a54c` during base initialization,
then installs `0x49a282` at `0x415c60`; the latter table's slot `+0x78` is
`0x417898`. Type-zero setup at `0x423c69` calls `0x417aa8` for each
nonnegative sequence entry, passing the resolved object, parent structure,
and sequence position. `0x417aa8` stores the latter two values at object
offsets `0x45` and `0x49`. When the object's dword at `+0x2e` is
`0xffff8000`, it prepares a temporary three-component base, dispatches through
slot `+0x78`, and copies the resulting vector to object offsets `0x26`,
`0x2a`, and `0x2e`. The consumer at `0x417898` skips the MFORMS lookup for
sequence position zero. This narrows the lifecycle and data flow but does not
identify the object's domain role or the vector's units.

Another method in the same table is at slot `+0x70` (`0x4187d0`). It passes a
pointer to offset `0x26` and another vector to `0x492828`, which reads the first
two 32-bit values from each pointer, subtracts them component-wise, calls
`0x492800`, and adds `0xc000`. The caller compares that result with its
16-bit field at `+0x10` and a `0x4000` threshold. This confirms downstream
use of the first two values in an angle-like calculation, but not their axes,
units, or gameplay role. After an angle-difference check and a count/weight
calculation through `0x413c68`, the method considers 29 two-byte entries at
object offset `0x20e`. For each nonzero entry that passes a global-setting
check, it dispatches through slot `+0x58` (`0x41b60c`) to write a candidate
three-component vector. That method indexes 18-byte records through a pointer
at object offset `0x1fa`; a zero dword at record offset `+0x0e` selects the
object's current vector, while the other branch performs additional indexed
lookups and transforms. The caller compares the candidate with its input
vector using `0x492780`; if the returned distance-like value is below the
supplied threshold, it computes a scaled value and dispatches the entry index,
scaled value, and context through slot `+0x74` (`0x417de4`). The 29 entries'
meaning and the consumer's gameplay effect remain unknown.

The slot `+0x74` implementation first checks a state/global guard and the
selected two-byte entry. It then builds per-member values from the lookup data
at `+0x206` and dispatches each non-null member through virtual slot `+0x68`.
The list is heterogeneous: `0x4175dc` creates it through `0x4104ec` or
`0x40fff8`, and the builder installs type-specific member vtables. In the
observed factory paths, their slot `+0x68` targets are `0x40ee0c`, `0x40ee38`,
`0x40ee90`, or `0x40ef6c`. The common `0x40ee0c` path calls `0x40f57c` when
the supplied value is `0x100` and member byte `+0x49` is clear; `0x40f57c`
sets that byte, clears member field `+0x10`, derives a transform from member
and parent data, and obtains an instance from the global pool at `0x4a96c6`.
Pool initialization at `0x408860` configures that pool for `0x96` elements
of `0x61` bytes. Nearby class-name strings include `ObjPool<DEBRIS>`,
`DEBRIS *`, and `DEBRIS`; the path therefore confirms construction of a
DEBRIS-typed pool object, without establishing the gameplay trigger or role.
Other observed slot `+0x68` handlers update member fields `+0x7f` or `+0x63`.
The pool's own vtable slot `+0x68` (`0x42200c`) is distinct from these member
callbacks and sets a byte at pool-object offset `+0xb1`.

The callback bodies refine the routing without identifying gameplay names.
`0x40ee0c` invokes `0x40f57c` only when its final argument is `0x100` and the
member byte at `+0x49` is clear. That helper sets the byte, clears member field
`+0x10`, takes an object from the pool at `0x4a96c6`, and initializes it using
the member's retained source record and derived data. `0x40ee38` first calls
the common handler, sets member `+0x7f` to 20, and, for a final argument above
128, subtracts a fixed-point-scaled value based on `(argument - 128) / 25`.
`0x40ef6c` calls the common handler and stores the low word of its final
argument at `+0x7f`. `0x40ee90` also calls the common handler; when member
`+0x7b` is zero, it branches on the word pointed to by member `+0x20`. State
0 uses masked random checks across bins derived from its third and fourth
arguments and may call `0x40f57c`; state 2 updates member word `+0x63` using
`1024 - 102 * ((final argument - 128) / 25)` when the final argument exceeds
128. These are observed state and field effects; the arguments' gameplay
meanings and the debris object's role remain unresolved.

The DEBRIS pool lifecycle is traced beyond construction. `0x408860` creates
the pool at `0x4a96c6` with 150 elements of `0x61` bytes and a separate
40-pointer cleanup queue at `0x4a96ca`. `0x40f57c` acquires an element through
`0x471a24`, initializes its base fields with `0x408940`, and derives further
position/velocity fields in `0x4089e4`. The simulation loop at `0x45f5ba`
walks active pool entries through `0x471b64` and updates each with `0x408bd8`.
When an update reports completion, the object is queued; after iteration,
`0x4083e0` calls `0x478538`, which invokes the object's virtual slot `+0x08`
(`0x40f7e6`) and removes its list node through `0x471abc`, returning the slot
to the free list. The queue count is then reset. This establishes allocation,
update, cleanup, and reuse; the update conditions and gameplay meaning of the
object's fields remain unresolved.

The concrete member constructor `0x40e074` forwards the builder's `0x1a`-byte
source-record pointer to base initializer `0x40df30`, which retains it at
member offset `+0x18`. A separate method at `0x40e0e0` reads byte `+0x07`
through that pointer before a table lookup. This confirms that member methods
can revisit the source record; the byte's meaning remains unknown.

The source `0x1a`-byte records are distinct from the script's local `0x86`-byte
records. Before member construction, `0x4175dc` calls `0x420634`, which reads
the word at the object field `+0x1f2`, adds global word `0x4a9df4`, and resolves
a six-byte descriptor in the table rooted at `0x4a9968`. The descriptor's
first word is passed as the member count and its dword at `+0x02` as the
source-record pointer; `0x40fff8` advances that pointer by `0x1a` per member.
Active model indices are compacted by `0x41ff10`, which increments the
descriptor count; `0x40fecc` then allocates six bytes per registered index
before the model-load pass. In that pass, `0x4201a8` obtains a per-model
basename, resolves a resource using the extension token at `0x4a0a18`
(`gl`), and calls `0x40fee8`. That reader stores a 16-bit count and a pointer
to `count * 0x1a` bytes in the selected descriptor. This traces descriptor
population to a per-model `.gl` resource. The selector byte at `+0x17` is
known, and the local script-row/model pairing is established for the supplied
demos below; the other member-record fields remain unresolved.

The builder's `0x1a`-byte records contain a signed-byte selector at `+0x17`.
It indexes two caller-supplied word tables with that selector, producing a
primary code and a companion word. A negative primary code is coerced to zero,
and zero writes a null member slot. For a nonzero primary code, `0x40fe84`
resolves a `0x58`-byte-stride record from the table rooted at `0x4a9970` and
reads its word at `+0x3e`. Code `0x22` uses the companion word in a pair lookup
through `0x40ffc8`; code `0x21` skips those explicit lookup branches; other
codes select a `0x24`-byte-stride record through `0x40ffb0` and the table
rooted at `0x4a9980`. The primary code, when in `0..32`, is then mapped through
the 33-byte table at `0x4100fd`:

```
0, 8, 8, 8, 8, 8, 7, 5, 5, 5, 5, 5, 5, 8, 8, 8, 8,
5, 9, 5, 5, 8, 7, 5, 5, 5, 6, 0, 5, 4, 3, 2, 1
```

The mapped value selects a constructor branch, not a proven gameplay type
name. The outer setup call at `0x4258a2` supplies the two lookup tables either
from a local `0x86`-byte record at offsets `+0x2a` and `+0x6a`, or from
offsets `+8` and `+0x20` of a selected `0x7e`-byte record. In the local-record
path, these pointers cover 32 and 14 signed words respectively. The three
supplied demo tapes contain 13,520-byte script components that parse as 18,
16, and 12 such local records. The tape recorder labels the component
`data\script.dat`, while the setup reader opens literal `data\script`; whether
the playback/resource layer aliases these names is unresolved. The parsed
primary tables contain values from `-1` through `391`, and companion tables
contain values from `-1` through `100`.

Each local record's word at `+0x28` is forwarded as the model index to
`0x415bb0`. That constructor passes it through `0x41ff00` to select the
registered model descriptor; the name table loaded from `NAM/MECHS.NAM`
resolves these zero-based indices to the model basenames. Cross-referencing
the local rows with their `.GL` selectors gives:

| Tape | Local model indices, names, and row counts | Selected primary-code range |
|---|---|---|
| DEMO1 | `1` RAPTOR2 ×1; `2` TOMAHAWK ×1; `10` STINGRAY ×1; `12` RAMSES ×7; `13` ACHILLES ×5; `17` DIABLO ×3 | `0..15` |
| DEMO2 | `5` APOCA ×4; `13` ACHILLES ×2; `14` HYPERION ×2; `17` DIABLO ×6; `19` SCARAB ×2 | `0..24` |
| DEMO3 | `5` APOCA ×1; `8` RAZOR ×1; `9` MONGOOSE ×5; `10` STINGRAY ×5 | `0..25` |

All selectors used by these models are in `0..9`, within both local table
widths (32 and 14 words). Applying each matched model's selector sequence to
its rows yields nonnegative primary codes no greater than the ranges above;
the companion values are `1..5`. The larger and negative primary values occur
at unselected table slots in these samples. This establishes in-bounds
lookups for the supplied local rows, not for arbitrary or altered data. It
does not cover the alternate `player.mec` table or the distinct update lookup in
`0x417de4`, which adds `0x13` to the source selector before indexing the
runtime table at parent offset `+0x206`. The alternate-record path initializes
that runtime table through `0x415068`, using the record's fixed subfields at
`+0x3c`, `+0x56`, and `+0x6a`; its loops build runtime entries including
indices `19..28` from the ten-word array at `+0x6a`. Consequently, the raw
local-record constructor arrays cannot establish those update values or
explain the large values at other script-table slots.

The alternate `0x7e`-byte records are built by `0x424308` from
`data\player.mec`: the file provides a record count, then each record's word
at `+6` determines the length of two signed-word arrays at `+8` and `+0x20`.
The loader uses a `0x7e` in-memory stride and also reads fixed fields at
`+0x3a`, `+0x3c`, `+0x56`, and `+0x6a`. The demo tapes contain 1, 4, and 1
such records, with array lengths `[9]`, `[10, 10, 9, 9]`, and `[7]` in
DEMO1/2/3. Values in the parsed primary arrays range from 3 to 32, and
companion values from 1 to 5; no in-array primary value exceeds 32. However,
the model-resource selectors extend through 9. The loader stores the record's
`+4` word as a model index at position `localModelCount + recordIndex`;
`0x41ff10` registers that index, and `0x42049c` later resolves registered
indices through the `NAM/MECHS.NAM` name table. The tape/model matches are:

| Tape | `player.mec` model indices and names | Array lengths | GL selectors |
|---|---|---|---|
| DEMO1 | `5` → `APOCA` | `[9]` | `[0..8]` |
| DEMO2 | `6, 6, 5, 5` → `OGRE, OGRE, APOCA, APOCA` | `[10, 10, 9, 9]` | `[0..9], [0..9], [0..8], [0..8]` |
| DEMO3 | `8` → `RAZOR` | `[7]` | `[0..6]` |

Thus every selector in these matched player records is within its declared
array length, and each in-range constructor primary value is at most 32. This
resolves the apparent short-array mismatch for the supplied tapes; it does not
validate other `player.mec` data. The fixed ten-word `+0x6a` arrays are all
100 in the sampled player records; `0x415068` combines them with other record
and metadata values to build the runtime table, but the resulting field
semantics remain unknown. Separately, `0x40fe84` reads the weapon metadata
word at `+0x3e` before checking whether the primary code exceeds 32; larger
codes then skip constructor dispatch, and that metadata lookup has no visible
upper-bound check.

The selector sequences extracted from the model resources are:

| `.GL` basename(s) | Signed selectors at record `+0x17` |
|---|---|
| `OUTLAW` | `[2, 1, 0]` |
| `RAPTOR2`, `TOMAHAWK` | `[4, 2, 0, 3, 1]` |
| `SAMSON` | `[6, 5, 2, 0, 3, 1, 7, 4]` |
| `COLOSSUS` | `[8, 7, 2, 0, 6, 5, 3, 1, 4]` |
| `APOCA` | `[6, 5, 2, 0, 3, 1, 8, 7, 4]` |
| `OGRE` | `[8, 7, 2, 0, 6, 5, 3, 1, 4, 9]` |
| `MAVERICK` | `[2, 0, 3, 1]` |
| `RAZOR` | `[4, 5, 1, 0, 2, 3, 6]` |
| `MONGOOSE`, `STINGRAY` | `[2, 1, 0]` |
| `MIRIMAC` | `[1, 2, 0, 5, 3, 4]` |
| `RAMSES` | `[1, 2, 3, 0]` |
| `ACHILLES` | `[3, 6, 5, 1, 0, 4, 2]` |
| `HYPERION` | `[6, 5, 2, 0, 3, 1, 7, 4]` |
| `PITBULL` | `[0]` |
| `SPIDER` | `[]` |
| `DIABLO` | `[4, 5, 0, 1, 2, 3, 6, 7]` |
| `HEADHUNT` | `[4, 2, 5, 3, 0, 1, 6, 7]` |
| `SCARAB` | `[0, 1, 2, 3, 4]` |
| `CERBERUS` | `[0, 1, 2, 3, 4, 5, 6, 7]` |

Initializer `0x40fc8c` builds the global metadata tables by loading resources
under the keys `weapons` and `proj`; it allocates `0x58`-byte records for the
first and `0x24`-byte records for the second. Their input headers report 33
weapon records and 27 projectile records; the weapon reader decodes the stream
into its in-memory records, so `0x58` is not established as the on-disk weapon
record width. The local volume index contains `DAT/WEAPONS.DAT` and
`DAT/PROJ.DAT`. Static names associated with the first table include `ATC20`,
`LAS100`, `PBEAM`, and `SHIELD`, supporting a weapon/projectile-metadata
connection without proving the game meaning of each per-record selector or
callback.

The weapon reader's observed sequence (eight-byte prefix with an optional
four-byte array, a two-byte field followed by a two-byte count and optional
eight-byte array, then a 48-byte tail) consumes all 3,790 bytes of the local
`WEAPONS.DAT` when applied to its 33 records. The name-pointer table aligns
one-to-one with those records.
The field at in-memory offset `+0x3e` is used as a projectile-table index for
values `0..0x1a`; the only out-of-range values in this file are `0x21` on the
`ECM` entry and `0x22` on entries named `6`, `8`, `10`, and `24`, which take
the special dispatch branches above. This establishes the field's role as a
projectile selector/special-case code, but not the semantics of those two
special cases. Grouped by the 33-byte map's constructor branch, the named
entries are: branch 8 (`ATC20` through `ATC100`, `6`, `8`, `10`, `24`,
`MISSL`); branch 7 (`ELF`, `ELF2`); branch 5 (both `EMP` entries, `LAS100`
through `LAS500`, both `PBEAM` entries, `EMP2`, `PBW2`, `PLAS`, `MAGN`);
branch 9 (`ECM`); branch 6 (`LAEW`); branch 4 (`TARG`); branch 3 (`SHIELD`);
branch 2 (`TURBO`); branch 1 (`ENERGY`). The empty-name record and `MINE`
map to branch 0. Combining the factory calls with their installed vtables,
branches 1, 2, 3, and 9 select callback `0x40ee0c`; branch 4 selects
`0x40ef6c`; branches 5 and 7 select `0x40ee38`; and branches 6 and 8 select
`0x40ee90`. Branch 0 has no factory call in the observed switch path. These
branch numbers identify construction and callback routing only, not behavior.

The method calls `0x417bec` to compute a lookup-derived value, including an
intermediate signed numerator/denominator ratio scaled by `0x100`, and writes
the result at `+0x228`. It also sets several state bytes in the region
beginning at `+0x92` and can notify a non-null context through its slot
`+0x60`. One branch redispatches slot `+0x74` with entry zero, scalar
`0x7530`, and a null context. Its direct body does not write the position-like
triple at `+0x26`; indirect effects through callbacks remain possible. A
nearby class-name string is `ObjPool<FLYER>`, without establishing what
`FLYER` represents in gameplay.

Setup method `0x417aa8` compares the input dword at `+0x2e` with
`0xffff8000` and enters the lookup-and-copy path only on a match. Separately,
routine `0x418f74` copies all three dwords at object offset `+0x26` and compares
that vector with candidate vectors at the same offset through `0x492780`.
The helper subtracts all three components and computes a scalar using
approximate norm routine `0x47dd66`; that result gates candidate selection,
with a selected pointer stored at `+0x2b0`. This ties the third stored value
to a three-component position-like vector and a distance-like comparison, but
does not establish units or the object's domain role.

The local loose `DATA/MFORMS.DAT` and `SIMVOL0.VOL:dat/MFORMS.DAT` are both
142 bytes and contain five records. `NAM/MECHS.NAM` is a separate model-name
list used by DBSIM's model-name table loader; its relationship to this
MFORMS table is unverified. Tests use generated fixtures; game assets remain
runtime-only.
