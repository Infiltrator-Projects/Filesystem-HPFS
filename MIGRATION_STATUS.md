# HPFS Common V2 migration

The standalone AMD64 module exports only `infiltrator_filesystem_api_v2`. It reads allocation trees and Dnode directories and supports case-insensitive ASCII lookup. The writable profile uses a single root Dnode and up to 32 regular files with 1–27 byte names and up to eight allocation runs per Fnode. It uses 512-byte HPFS sectors on 512 or 4096 byte media.

## 4. Integrity, mutation, allocation and recovery

The offline formatter accepts 4 KiB aligned volumes from 16 MiB through 2 GiB. Updates use the spare block dirty bit and publish replacement storage before freeing superseded allocations. Reconciliation derives ownership from the live directory and Fnodes. It rejects conflicting ownership and live blocks marked free. Relocation supports ordinary and 10% growth plans. The wider reader can encounter media outside this writable subset.

## 5. Build, installation and release

The target installation is `/System/Filesystems/HPFS.so` and `/System/Resources/Documentation/Filesystem-HPFS.pdf`. The [v0.1.1 runtime release](https://github.com/Infiltrator-Projects/Filesystem-HPFS/releases/tag/v0.1.1) is published with portable amd64 DEB and native RUN assets. For development, check out the pinned Libraries revision shown in CI, then run `make check`.

## 6. Qualification and limitations

Tests include byte-authored trees, both logical sector sizes, interrupted publication, rename reconciliation and corrupt allocation metadata. The media job exercises an extracted DEB with the Defragmenter, including 16 payloads, an intentional corruption, two relocation policies and new-process recovery. Original OS/2 exchange, code pages beyond ASCII, extended attributes, active hotfix remapping, HPFS386 and physical boot remain unverified.

