# Filesystem-HPFS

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

High Performance File System (HPFS). This repository is the designated independent implementation home for InfiltratorOS. **Independent read-only Common V2 development provider. v0.1.1 runtime release published.**

## 2. On-disk architecture and invariants

Super/spare blocks, bands and allocation bitmaps, fnodes/anodes, dnode trees, code pages, extended attributes and hotfix mapping must be interpreted together. Validate collation and redirected sector addresses before traversing metadata. The qualified development profile is narrower than the complete format.

## 3. Common V2 implementation and capabilities

The local implementation exports only `infiltrator_filesystem_api_v2`. CORE provides probe, mount, unmount, stat, enumeration and read; VOLUME and METADATA are negotiated from the descriptor. Hosted and import-free AMD64 firmware builds share the native engine. Clean standard HPFS, ASCII case-insensitive names, bitmap and directory-band validation, fnode/anode extent trees and dnode directories. Byte-authored tests passed; historical OS/2 media, code pages, extended attributes, hotfix remapping, HPFS386 and signed firmware boot remain unqualified.

## 4. Integrity, mutation, allocation and recovery

Mutation, formatting, check/repair and DEFRAG map/plan/execute/verify/recover require format-specific allocation and ordering invariants, exclusive writable host access and demonstrated interruption recovery. Until qualified, reject them before writing. Preserve native disk semantics and do not add a kernel or FUSE fallback as an alternative filesystem authority.

## 5. Build, installation and release

The target installation is `/System/Filesystems/HPFS.so` and `/System/Resources/Documentation/Filesystem-HPFS.pdf`. The [v0.1.1 runtime release](https://github.com/Infiltrator-Projects/Filesystem-HPFS/releases/tag/v0.1.1) is published with portable amd64 DEB and native RUN assets. For development, check out the pinned Libraries revision shown in CI, then run `make carrier`.

## 6. Qualification and limitations

Exact tested source [d36c85b11ceb](https://github.com/Infiltrator-Projects/Filesystem-HPFS/commit/d36c85b11cebedf1ea9402ae8b18e5beb93bf5e3); [passing provider CI 45954671125](https://github.com/Infiltrator-Projects/Filesystem-HPFS/actions/runs/45954671125). Clean standard HPFS, ASCII case-insensitive names, bitmap and directory-band validation, fnode/anode extent trees and dnode directories. Byte-authored tests passed; historical OS/2 media, code pages, extended attributes, hotfix remapping, HPFS386 and signed firmware boot remain unqualified. Formatting, writes, repair and defragmentation remain unqualified.

## 7. Technical references and provenance

- [Technical reference (PDF)](docs/HPFS.pdf) — original-format technical reference as one integrated manual and [PDF stream source](docs/HPFS.pdfstreams); not an operational manual.

- [Pinned central source baseline](https://github.com/Infiltrator-Projects/Filesystems/tree/101026021d9088d80b7f0f472d9061f0e2c688a3/native/filesystems/hpfs)
- [Native design](native/filesystems/hpfs/DESIGN.md)
- [Migration and qualification plan](MIGRATION_STATUS.md)
- [Original-format reference source](docs/HPFS.pdfstreams) and [PDF](docs/HPFS.pdf)
- [Project philosophy](docs/PHILOSOPHY.md)
- [Common ABI](https://github.com/Infiltrator-Projects/Libraries)

Preserve inherited notices and licences on source extraction; new project-authored code uses GPL-3.0-or-later. The [technical reference](docs/HPFS-TECHNICAL-REFERENCE.md) expands original-format research. Central code or test results are not evidence of an independent provider.
