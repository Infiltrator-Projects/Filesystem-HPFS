# Filesystem-HPFS

## Offline engineering handbook

The [OS/2 HPFS handbook](docs/HPFS.pdf) explores **FNODEs, directory trees and bands**. Its 38 pages include a worked image, annotated source, field tables, I/O traces, recovery exercises and a linked index.

The lab pins the provider source at [484f74f9c154](https://github.com/Infiltrator-Projects/Filesystem-HPFS/tree/484f74f9c154d4f116420bbe78c5eacbdecf171c). It exercises the stated geometry. The project’s qualification limits still apply.

Save the original PDF and extract the attached `workshop.zip`. With the Linux development tools listed in the lab, run these commands from the checkout root using a fresh study directory.

```sh
mkdir study
pdfdetach -save 1 -o study/workshop.zip docs/HPFS.pdf
cd study
unzip -q workshop.zip
sh run.sh
python3 construct.py empty
python3 construct.py example
cmp example.img specimen.img
```

The Python constructors use the recorded sector placements for this example. The separate compiled exercise calculates the layout through the formatter. Both work on new regular files without network access. See `START.txt` and `ORIGIN` in the attachment for prerequisites and source revisions.

## Mandatory original operating-system compatibility

**Modern implementation; original filesystem behaviour; complete native compatibility.** This is a binding engineering requirement for this provider, not a claim that qualification is already complete.

- The authoritative target is the original on-disk format and the original operating system(s) for each supported historical version and variant. Use original specifications, manuals, reference implementations and observed original-system behaviour; a modern driver or utility is an independent oracle, not a substitute for the original system.
- Media created or modified by the Common V2 provider must be recognised and usable by the original system, and original-system media must be usable by the provider. Verify bidirectional creation, reading, writing, modification, remounting and native checking/repair wherever applicable. For non-file formats, apply the equivalent native lifecycle and semantics.
- Preserve native signatures, structures, allocation rules, metadata, names, limits, feature flags, ordering, recovery semantics and variant boundaries. Implement every applicable original feature; do not invent unsupported features or silently substitute another format. Default to the original-compatible profile; later legitimate native variants must be explicitly selected where necessary.
- Better algorithms, caching, memory management, indexing, allocation and defragmentation are encouraged only when their externally observable behaviour and resulting media remain fully compatible. No private on-disk journals, reserved-field markers, proprietary extensions or modernised format semantics. Do not consume reserved space contrary to original rules.
- The production implementation remains the canonical Common V2 shared object; no kernel VFS/FUSE, external formatter or alternate production engine may substitute for it. External implementations may be used as independent test oracles only.
- Qualification must include original-system interoperability on genuine hardware or an authentic original OS running in emulation/virtualisation, including both media origins, native limits and variants, and applicable native recovery/maintenance. Record OS/version, exact source revision, geometry, operations, evidence and limitations. Modern-tool exchange, internal tests, packaging, and publication are separate evidence; none alone establishes original-system parity. Never weaken tests or report unsupported operations as successful.
- Treat any discovered incompatibility as a defect, even after a stable release. Keep implementation completion, original-system interoperability and release status distinct; explicitly record unverified scope and do not claim full compatibility before it is demonstrated.


## 1. Purpose and format scope

High Performance File System (HPFS) for InfiltratorOS. Version 0.2 adds offline creation and mutation within the profile below.

## 2. On-disk architecture and invariants

Super/spare blocks, bands and allocation bitmaps, fnodes/anodes, dnode trees, code pages, extended attributes and hotfix mapping must be interpreted together. Validate collation and redirected sector addresses before traversing metadata. The qualified development profile is narrower than the complete format.

## 3. Common V2 implementation and capabilities

The standalone AMD64 module exports only `infiltrator_filesystem_api_v2`. It reads allocation trees and Dnode directories and supports case-insensitive ASCII lookup. The writable profile uses a single root Dnode and up to 32 regular files with 1–27 byte names and up to eight allocation runs per Fnode. It uses 512-byte HPFS sectors on 512 or 4096 byte media.

## 4. Integrity, mutation, allocation and recovery

The offline formatter accepts 4 KiB aligned volumes from 16 MiB through 2 GiB. Updates use the spare block dirty bit and publish replacement storage before freeing superseded allocations. Reconciliation derives ownership from the live directory and Fnodes. It rejects conflicting ownership and live blocks marked free. Relocation supports ordinary and 10% growth plans. The wider reader can encounter media outside this writable subset.

## 5. Build, installation and release

The target installation is `/System/Libraries/Filesystems/HPFS.so` and `/System/Resources/Manuals/Filesystems/HPFS.pdf`. The [v0.1.1 runtime release](https://github.com/Infiltrator-Projects/Filesystem-HPFS/releases/tag/v0.1.1) is published with portable amd64 DEB and native RUN assets. For development, check out the pinned Libraries revision shown in CI, then run `make check`.

## 6. Qualification and limitations

Tests include byte-authored trees, both logical sector sizes, interrupted publication, rename reconciliation and corrupt allocation metadata. The media job exercises an extracted DEB with the Defragmenter, including 16 payloads, an intentional corruption, two relocation policies and new-process recovery. Original OS/2 exchange, code pages beyond ASCII, extended attributes, active hotfix remapping, HPFS386 and physical boot remain unverified.

## 7. Technical references and provenance

- [Technical reference (PDF)](docs/HPFS.pdf) — original-format technical reference as one integrated manual and [PDF stream source](docs/HPFS.pdfstreams); not an operational manual.

- [Pinned central source baseline](https://github.com/Infiltrator-Projects/Filesystems/tree/101026021d9088d80b7f0f472d9061f0e2c688a3/native/filesystems/hpfs)
- [Native design](native/filesystems/hpfs/DESIGN.md)
- [Migration and qualification plan](MIGRATION_STATUS.md)
- [Earlier compact edition drawing source](docs/HPFS.pdfstreams) and [PDF](docs/HPFS.pdf)
- [Project philosophy](docs/PHILOSOPHY.md)
- [Common ABI](https://github.com/Infiltrator-Projects/Libraries)

Preserve inherited notices and licences on source extraction; new project-authored code uses GPL-3.0-or-later. The [technical reference](docs/HPFS-TECHNICAL-REFERENCE.md) expands original-format research. Central code or test results are not evidence of an independent provider.
