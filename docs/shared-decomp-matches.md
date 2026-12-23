# Shared decomps: DC's library routines matched in TMB and VP2S

Step 2 of `docs/specs/shared-decomp.md`. Each of DC's hand-written library routines (`DC_ROUTINE` in DC_Recomp's
`decomp/src/{clib,syslib,cxxrt,vector}.cpp`) is hashed at its address in DC's ELF (SCUS_971.11; its extent the
symbol's size, else up to the next function symbol) with `tools/decomp_sig.py`, and looked up among TMB's function
symbols (SCUS_971.01) and VP2S's functions (SLUS_214.52, stripped: the extents of VP2S's function map
`recomp/maps/main.map`, whose ELF hash it records). A match is an exact signature (hash and length) whose scan is
complete. Several functions of one game can share a signature (stubs, `close`/`ioctl`/`lseek`): every one is listed.

## Totals

| | routines | with a match in TMB | in VP2S | in both |
|---|---|---|---|---|
| clib | 223 | 178 | 154 | 150 |
| syslib | 253 | 180 | 61 | 60 |
| cxxrt | 18 | 2 | 2 | 2 |
| vector | 46 | 2 | 1 | 1 |
| **all** | **540** | **362** | **218** | **213** |

DC's 540 routines have 493 distinct signatures (DC writes some functions twice: one shared routine binds them all).
By signature: 327 match in TMB, 190 in VP2S. Distinct functions matched: 432 of TMB's (of 3,568 function symbols), 263 of
VP2S's (of 6,568 mapped functions). The library
(`runtime/decomp/lib/`) has 492 routines: one per signature, less `PickUpNearPoly__6CFrameFP6CCPolyRC7CBoxVu0` (DC's own
CFrame code, recursive through DC-only Call hooks, matching nothing elsewhere).

## C library and runtime (newlib, libm, libgcc, CodeWarrior EH, crt0): `clib.cpp`

| DC | routine | signature | TMB | VP2S |
|---|---|---|---|---|
| 0x100008 ENTRYPOINT | ENTRYPOINT | ed23388819cd698d/0x10 | - | - |
| 0x100018 func | func | 4df5b6f4472bec38/0x98 | - | - |
| 0x1000b0 _exit | _exit | 8a08882dfcfca6c0/0x8 | - | - |
| 0x1000b8 _root | _root | 1c22e9d1ad43e3f5/0x8 | 0x1000b8 _root | - |
| 0x1000c0 _dpfeq | _dpfeq | a10c649b9606ba18/0x24 | - | - |
| 0x1000f0 _dpfne | _dpfne | 473deac2a992eaf4/0x20 | - | - |
| 0x100110 _dpflt | _dpflt | 52bf343b4238ac87/0x20 | - | - |
| 0x100130 _dpfle | _dpfle | 94ce96ebcd35d7e2/0x24 | - | - |
| 0x100160 _dpfgt | _dpfgt | f13e79b762c5ce55/0x20 | - | - |
| 0x100180 _dpfge | _dpfge | d8f773feaf1cec18/0x24 | - | - |
| 0x1001a8 abort | abort | 47c8338ad5296ca3/0x20 | 0x21c248 abort | 0x12fbf8 fn_12fbf8 |
| 0x1001c8 abs | abs | 6562aa6d36b1877f/0x14 | - | - |
| 0x1001e0 __assert | __assert | e23662dd3df5b645/0x34 | - | - |
| 0x100218 atof | atof | 05251b950debaba8/0x1c | - | - |
| 0x100238 atoi | atoi | b7a0d99eb62f34bf/0x28 | - | 0x12fc30 fn_12fc30 |
| 0x100320 _close_r | _close_r | 9952cc3128c2f534/0x58 | 0x21fd20 _close_r | 0x12fd18 fn_12fd18 |
| 0x100378 quorem | quorem | fe52a14dd622c363/0x214 | 0x21fd78 quorem | 0x12fd70 fn_12fd70 |
| 0x100590 _dtoa_r | _dtoa_r | 49686fb21660231e/0x11cc | 0x21ff90 _dtoa_r | - |
| 0x101760 __errno | __errno | e16fd8d852841edd/0xc | 0x1c00f0 isEnabled__7CsColorv, 0x21c300 __errno | 0x131158 fn_131158 |
| 0x101770 exit | exit | a3dfd2b2cd0a41f2/0xb0 | - | - |
| 0x101820 fflush | fflush | 17e8ab2c6fe3740f/0x104 | 0x221160 fflush | 0x131168 fflush |
| 0x101928 std | std | 4eac86e47670c686/0x58 | 0x21c310 std | 0x131270 fn_131270 |
| 0x101980 __sfmoreglue | __sfmoreglue | 47a3e09cd7d3225c/0x70 | 0x21c368 __sfmoreglue | 0x1312c8 fn_1312c8 |
| 0x1019f0 __sfp | __sfp | 87591983127e8989/0xe0 | 0x21c3d8 __sfp | 0x131338 fn_131338 |
| 0x101ad0 _cleanup_r | _cleanup_r | d98ec8283859f8c9/0xc | 0x189150 thunderstormGetCloudPos__FP8_fvector, 0x21c4b8 _cleanup_r | 0x131418 fn_131418 |
| 0x101ae0 _cleanup | _cleanup | 0850457d613106a7/0xc | 0x21c4c8 _cleanup | 0x131428 fn_131428, 0x13bf70 fn_13bf70 |
| 0x101af0 __sinit | __sinit | 4763cf59e629e9dc/0x8c | 0x21c4d8 __sinit | 0x131438 fn_131438 |
| 0x101b80 fiprintf | fiprintf | 76e34eb3cc419adb/0x34 | - | - |
| 0x101bb8 fprintf | fiprintf | 76e34eb3cc419adb/0x34 | - | - |
| 0x101f10 _malloc_trim_r | _malloc_trim_r | 2238d63f6cba498b/0x16c | 0x221588 _malloc_trim_r | 0x1317e8 _malloc_trim_r |
| 0x102080 _fstat_r | _fstat_r | d2173e4403215c94/0x5c | 0x21d608 _kill_r, 0x223118 _fstat_r | 0x131958 fn_131958, 0x1343d0 fn_1343d0 |
| 0x1020e0 __sfvwrite | __sfvwrite | 858369fbbc3169e2/0x3d8 | 0x2216f8 __sfvwrite | 0x1319b8 fn_1319b8 |
| 0x1024b8 _fwalk | _fwalk | a5f226f127956e4e/0x94 | 0x21c568 _fwalk | 0x131d90 fn_131d90 |
| 0x102550 _setlocale_r | _setlocale_r | 3e0704486e26017b/0x84 | 0x221ad0 _setlocale_r | 0x131e28 fn_131e28 |
| 0x1025d8 _localeconv_r | _localeconv_r | 69cfc1b3f9063fcc/0xc | 0x1d5068 hierGetBigBufAddr__Fv, 0x1d6198 hoserGetHoserInfo__Fv, 0x1eb318 plightGetParaLight__Fv, 0x1ec2b8 plightGetPktPtr__Fv, 0x1fc520 getLoadbarPacket__Fv, 0x201d60 ctxGetDefaultGSCtx__Fv, 0x2034c0 sceGsGetGParam, 0x21abc8 what__C9bad_alloc, 0x221b58 _localeconv_r, 0x225688 sceSifGetDataTable | 0x10d0f0 fn_10d0f0, 0x121cc0 fn_121cc0, 0x131eb0 fn_131eb0 |
| 0x1025e8 setlocale | setlocale | 23a970466f8b527f/0x2c | 0x21d588 signal, 0x221b68 setlocale | - |
| 0x102618 localeconv | localeconv | 6d7dc2101ce1566b/0x24 | 0x21d5b8 _init_signal, 0x221b98 localeconv | 0x131ef0 fn_131ef0, 0x134380 fn_134380 |
| 0x102640 _lseek_r | _lseek_r | f8895d40977546bd/0x60 | 0x21fbb0 _write_r, 0x221bc0 _lseek_r, 0x222fb0 _read_r | 0x131f18 fn_131f18, 0x133fc0 fn_133fc0, 0x136ad8 fn_136ad8 |
| 0x1026a0 __smakebuf | __smakebuf | 9e5958b8fc7456e9/0x150 | 0x221c20 __smakebuf | 0x131f78 fn_131f78 |
| 0x102828 malloc_extend_top | malloc_extend_top | ce6e683cfa69be30/0x254 | 0x21c638 malloc_extend_top | 0x132100 malloc_extend_top |
| 0x1031f8 _mbtowc_r | _mbtowc_r | 19a2ad46a3dff437/0x3c | 0x221d70 _mbtowc_r | 0x132ad0 _mbtowc_r |
| 0x103238 memchr | memchr | d34866b7520a2092/0xe0 | 0x221dac memchr | 0x132b10 memchr |
| 0x103318 memcmp | memcmp | 55d32b9e4bdb8c34/0x94 | 0x22a2c8 memcmp | 0x132bf0 memcmp |
| 0x103460 memmove | memmove | d879b0c5c18b0374/0x104 | 0x221e8c memmove | 0x132d38 memmove |
| 0x103628 __malloc_lock | __unwinding_cleanup | ab4ed038f9749a0c/0x8 | 0x1082c0 aiGetBestPointToBeDrivingNow__7Vehicle, 0x112cb0 CheckCollisions__7BurnMan, 0x11dcb8 CheckMinionCombo__5Combo, 0x120020 Death2Init__Fv, 0x12bf78 setupCheapDriving__12FodderDriver, 0x1523b8 saveAnimConfig__10Pedestrian, 0x1524d8 moveForward__10Pedestrianf, 0x159948 prisonShipInitBefore__Fv, 0x171990 updateHudSound__8HudSoundP7Vehicle, 0x171c90 playTankerHornSound__14FinalBossSoundP8_fvector, 0x176568 setACUnitDestroyed__16PrisonLevelSoundi, 0x17d0b0 updateWeaponSound__11WeaponSoundP7Vehicle, 0x18ffe0 uiFadeAmb__Fif, 0x1bdc18 animationSetChain__FR11_animHandleT0, 0x1c2c28 filePrintFileStatus__Fv, 0x1c3698 fileOutputTime__Fv, 0x1c3810 fogInitStats__Fv, 0x1d6a58 ieGsTweakInit__24IncognitoEntertainmentGSv, 0x1d6a60 tweakSetGsStuff__24IncognitoEntertainmentGSv, 0x1e74b8 particleUpdatePickupFX__FP3_csi, 0x1ebf80 plightUpdateLights__Fv, 0x1ec618 readBufDelete__FP7ReadBuf, 0x1ecd68 init__8resetcom, 0x1ecee0 getFileName__8resetcomPc, 0x1ef3b8 terrainTestCollision__Fv, 0x1f6530 terrainUpdateEarthQuake__Fi, 0x1f6538 terrainUpdateDeform__Fi, 0x1f7080 todInitStats__Fv, 0x1f87b8 DeleteEntry__12CTODLinkListi, 0x1f8808 SortList__12CTODLinkList, 0x1fbd18 preloadShellTextureFile__10BlitMasterPCc, 0x1fde98 viewTweakInit__Fv, 0x1fede0 voBufDelete__FP5VoBuf, 0x216900 __empty, 0x217108 __unwinding_cleanup, 0x21d178 __malloc_lock, 0x21d180 __malloc_unlock, 0x226d40 _sceFsSemInit, 0x226d48 _sceFsSemExit, 0x226d58 _sceFsSigSema, 0x226d60 _sceFsIntrSigSema | 0x102b88 fn_102b88, 0x103640 fn_103640, 0x104f48 fn_104f48, 0x1054c0 fn_1054c0, 0x105938 fn_105938, 0x106308 fn_106308, 0x106330 fn_106330, 0x106368 fn_106368, 0x109098 fn_109098, 0x109218 fn_109218, 0x109b70 fn_109b70, 0x113a98 fn_113a98, 0x1187d0 fn_1187d0, 0x11f630 fn_11f630, 0x11fb10 fn_11fb10, 0x1201c0 fn_1201c0, 0x120610 fn_120610, 0x121080 fn_121080, 0x123214 fn_123214, 0x124870 fn_124870, 0x12b4c4 fn_12b4c4, 0x12ba44 fn_12ba44, 0x12c71c fn_12c71c, 0x132f00 fn_132f00, 0x132f08 fn_132f08, 0x132fdc fn_132fdc, 0x1332c4 fn_1332c4, 0x138754 fn_138754, 0x138794 fn_138794, 0x13a794 fn_13a794, 0x149568 fn_149568 |
| 0x103630 __malloc_unlock | __unwinding_cleanup | ab4ed038f9749a0c/0x8 | 0x1082c0 aiGetBestPointToBeDrivingNow__7Vehicle, 0x112cb0 CheckCollisions__7BurnMan, 0x11dcb8 CheckMinionCombo__5Combo, 0x120020 Death2Init__Fv, 0x12bf78 setupCheapDriving__12FodderDriver, 0x1523b8 saveAnimConfig__10Pedestrian, 0x1524d8 moveForward__10Pedestrianf, 0x159948 prisonShipInitBefore__Fv, 0x171990 updateHudSound__8HudSoundP7Vehicle, 0x171c90 playTankerHornSound__14FinalBossSoundP8_fvector, 0x176568 setACUnitDestroyed__16PrisonLevelSoundi, 0x17d0b0 updateWeaponSound__11WeaponSoundP7Vehicle, 0x18ffe0 uiFadeAmb__Fif, 0x1bdc18 animationSetChain__FR11_animHandleT0, 0x1c2c28 filePrintFileStatus__Fv, 0x1c3698 fileOutputTime__Fv, 0x1c3810 fogInitStats__Fv, 0x1d6a58 ieGsTweakInit__24IncognitoEntertainmentGSv, 0x1d6a60 tweakSetGsStuff__24IncognitoEntertainmentGSv, 0x1e74b8 particleUpdatePickupFX__FP3_csi, 0x1ebf80 plightUpdateLights__Fv, 0x1ec618 readBufDelete__FP7ReadBuf, 0x1ecd68 init__8resetcom, 0x1ecee0 getFileName__8resetcomPc, 0x1ef3b8 terrainTestCollision__Fv, 0x1f6530 terrainUpdateEarthQuake__Fi, 0x1f6538 terrainUpdateDeform__Fi, 0x1f7080 todInitStats__Fv, 0x1f87b8 DeleteEntry__12CTODLinkListi, 0x1f8808 SortList__12CTODLinkList, 0x1fbd18 preloadShellTextureFile__10BlitMasterPCc, 0x1fde98 viewTweakInit__Fv, 0x1fede0 voBufDelete__FP5VoBuf, 0x216900 __empty, 0x217108 __unwinding_cleanup, 0x21d178 __malloc_lock, 0x21d180 __malloc_unlock, 0x226d40 _sceFsSemInit, 0x226d48 _sceFsSemExit, 0x226d58 _sceFsSigSema, 0x226d60 _sceFsIntrSigSema | 0x102b88 fn_102b88, 0x103640 fn_103640, 0x104f48 fn_104f48, 0x1054c0 fn_1054c0, 0x105938 fn_105938, 0x106308 fn_106308, 0x106330 fn_106330, 0x106368 fn_106368, 0x109098 fn_109098, 0x109218 fn_109218, 0x109b70 fn_109b70, 0x113a98 fn_113a98, 0x1187d0 fn_1187d0, 0x11f630 fn_11f630, 0x11fb10 fn_11fb10, 0x1201c0 fn_1201c0, 0x120610 fn_120610, 0x121080 fn_121080, 0x123214 fn_123214, 0x124870 fn_124870, 0x12b4c4 fn_12b4c4, 0x12ba44 fn_12ba44, 0x12c71c fn_12c71c, 0x132f00 fn_132f00, 0x132f08 fn_132f08, 0x132fdc fn_132fdc, 0x1332c4 fn_1332c4, 0x138754 fn_138754, 0x138794 fn_138794, 0x13a794 fn_13a794, 0x149568 fn_149568 |
| 0x103638 _Balloc | _Balloc | 6d6e6b355bdfc39b/0xa8 | 0x221f90 _Balloc | 0x132f10 fn_132f10 |
| 0x1036e0 _Bfree | _Bfree | 7613be8986fd12c0/0x2c | 0x222038 _Bfree | 0x132fb8 fn_132fb8 |
| 0x103710 _multadd | _multadd | a1ed9aefbd2e1b04/0x114 | 0x222068 _multadd | 0x132fe8 fn_132fe8 |
| 0x103828 _s2b | _s2b | 209a5c538f19af74/0x148 | 0x222180 _s2b | 0x133100 fn_133100 |
| 0x103970 _hi0bits | _hi0bits | a8b1e689d1227e26/0x84 | 0x2222c8 _hi0bits | 0x133248 fn_133248 |
| 0x1039f8 _lo0bits | _lo0bits | 4aa87a54dd5c8b71/0xc0 | 0x222350 _lo0bits | 0x1332d0 fn_1332d0 |
| 0x103ab8 _i2b | _i2b | f61d86823d7282e0/0x38 | 0x222410 _i2b | 0x133390 fn_133390 |
| 0x103af0 _multiply | _multiply | 219c3eed210a5317/0x22c | 0x222448 _multiply | 0x1333c8 fn_1333c8 |
| 0x103d20 _pow5mult | _pow5mult | 5b0b50ba9a5c88ee/0x100 | 0x222678 _pow5mult | - |
| 0x103e20 _lshift | _lshift | c964b08b3badb3f1/0x178 | 0x222778 _lshift | 0x1336f8 fn_1336f8 |
| 0x103f98 __mcmp | __mcmp | f31fd09552573be9/0x68 | 0x2228f0 __mcmp | 0x133870 fn_133870 |
| 0x104000 __mdiff | __mdiff | c7e3389dc80b9712/0x190 | 0x222958 __mdiff | 0x1338d8 fn_1338d8 |
| 0x104190 _ulp | _ulp | d49a8b9dc2cbcdb3/0x98 | 0x222ae8 _ulp | - |
| 0x104228 _b2d | _b2d | 35503b0570363fd5/0x17c | 0x222b80 _b2d | 0x133b00 fn_133b00 |
| 0x1043a8 _d2b | _d2b | 41ee311e41ac033a/0x17c | 0x222d00 _d2b | 0x133c80 fn_133c80 |
| 0x104528 _ratio | _ratio | c43afb3c3c03dd3d/0xc0 | 0x222e80 _ratio | 0x133e00 fn_133e00 |
| 0x1045e8 _mprec_log10 | _mprec_log10 | 103e96755604842a/0x6c | 0x222f40 _mprec_log10 | 0x133ec0 fn_133ec0 |
| 0x104658 _printf_r | _printf_r | 839c346164420ade/0x3c | 0x21d188 _printf_r | 0x133f30 _printf_r |
| 0x104728 _read_r | _lseek_r | f8895d40977546bd/0x60 | 0x21fbb0 _write_r, 0x221bc0 _lseek_r, 0x222fb0 _read_r | 0x131f18 fn_131f18, 0x133fc0 fn_133fc0, 0x136ad8 fn_136ad8 |
| 0x104788 copysign | copysign | c3e842480111fcca/0x44 | - | - |
| 0x1047d0 isinf | isinf | 2ec1a5fb79e1460e/0x48 | 0x223010 isinf | 0x12d640 fn_12d640 |
| 0x104818 isnan | isnan | c2c073d6f6bc6c35/0x38 | 0x216330 isnan | 0x12d688 fn_12d688 |
| 0x104850 scalbn | scalbn | 6fce9a093de5b8e6/0x1b4 | - | - |
| 0x104a08 _sbrk_r | _sbrk_r | 0b427175b00b7db5/0x5c | 0x21d258 _sbrk_r | 0x134020 fn_134020 |
| 0x104a68 copysignf | copysignf | e9496d21d883b949/0x30 | 0x216740 copysignf | 0x12db90 fn_12db90 |
| 0x104a98 isnanf | isnanf | dad9bcf289570c8d/0x24 | 0x2165b8 isnanf | 0x12ddd8 fn_12ddd8 |
| 0x104ac0 scalbnf | scalbnf | 9e8fb61bea81bc9b/0x160 | 0x2165e0 scalbnf | - |
| 0x104c20 _init_signal_r | _init_signal_r | 65580c26c87b72ca/0x70 | 0x21d2b8 _init_signal_r | 0x134080 fn_134080 |
| 0x104c90 _signal_r | _signal_r | baa5632140f02145/0x8c | 0x21d328 _signal_r | 0x1340f0 fn_1340f0 |
| 0x104d20 _raise_r | _raise_r | 5a37210da304c174/0xf0 | 0x21d3b8 _raise_r | 0x134180 fn_134180 |
| 0x104e10 __sigtramp_r | __sigtramp_r | b4496b56d6eb0ee1/0xb8 | 0x21d4a8 __sigtramp_r | 0x134270 fn_134270 |
| 0x104ec8 raise | raise | 51a8708a3b119642/0x28 | 0x21c600 malloc, 0x21d560 raise, 0x21d5e0 __sigtramp | 0x1320c8 fn_1320c8, 0x134328 fn_134328 |
| 0x104ef0 signal | setlocale | 23a970466f8b527f/0x2c | 0x21d588 signal, 0x221b68 setlocale | - |
| 0x104f20 _init_signal | localeconv | 6d7dc2101ce1566b/0x24 | 0x21d5b8 _init_signal, 0x221b98 localeconv | 0x131ef0 fn_131ef0, 0x134380 fn_134380 |
| 0x104f48 __sigtramp | raise | 51a8708a3b119642/0x28 | 0x21c600 malloc, 0x21d560 raise, 0x21d5e0 __sigtramp | 0x1320c8 fn_1320c8, 0x134328 fn_134328 |
| 0x104f70 _kill_r | _fstat_r | d2173e4403215c94/0x5c | 0x21d608 _kill_r, 0x223118 _fstat_r | 0x131958 fn_131958, 0x1343d0 fn_1343d0 |
| 0x104fd0 _getpid_r | _getpid_r | d90f98996ff2f73d/0x1c | 0x2012f0 audioDecResume__FP8AudioDec, 0x218948 __eh_free, 0x21b1e0 _$_17__class_type_info, 0x21b270 _$_14__si_type_info, 0x21b2f8 _$_16__user_type_info, 0x21bf88 _$_17__array_type_info, 0x21bff8 _$_16__ptmd_type_info, 0x21c068 _$_16__ptmf_type_info, 0x21c0d8 _$_16__func_type_info, 0x21c148 _$_19__builtin_type_info, 0x21c1b8 _$_16__attr_type_info, 0x21c228 _$_19__pointer_type_info, 0x21d668 _getpid_r | 0x11e980 fn_11e980, 0x1211b0 fn_1211b0, 0x121210 fn_121210, 0x1230a8 fn_1230a8, 0x134430 fn_134430, 0x13f680 fn_13f680, 0x140198 fn_140198, 0x145790 fn_145790 |
| 0x104ff0 _sprintf_r | _sprintf_r | be3a3d5125d4eeb8/0x68 | 0x21d688 _sprintf_r | 0x134450 fn_134450 |
| 0x1050c8 __sread | __sread | b7c78809b20dd503/0x64 | 0x21d760 __sread | 0x134528 fn_134528 |
| 0x105130 __swrite | __swrite | e7e7ef0badd2c260/0x80 | 0x21d7c8 __swrite | 0x134590 fn_134590 |
| 0x1051b0 __sseek | __sseek | 839e64a2b7ee6701/0x68 | 0x21d848 __sseek | 0x134610 fn_134610 |
| 0x105218 __sclose | __sclose | c55f3487813f7606/0x20 | 0x21d8b0 __sclose | 0x134678 fn_134678 |
| 0x105238 strcasecmp | strcasecmp | 4697ef7283e186c2/0xb4 | - | - |
| 0x1052f0 strcat | strcat | 2edb21ea6c856a2c/0x12c | 0x21d8d0 strcat | 0x134698 strcat |
| 0x1057b8 strncmp | strncmp | 03fa35f4369e6778/0x1b8 | - | - |
| 0x105970 strncpy | strncpy | 15e08a4d22c24807/0x1bc | 0x21e0d0 strncpy | 0x134d18 strncpy |
| 0x105b30 _strtod_r | _strtod_r | 89d53656cd16ffcf/0xf00 | - | - |
| 0x106a30 strtod | setlocale | 23a970466f8b527f/0x2c | 0x21d588 signal, 0x221b68 setlocale | - |
| 0x106a60 strtodf | strtodf | 55674fe6d4a98254/0x24 | - | - |
| 0x106a88 strtok | strtok | 770b1b4d01d257bb/0x24 | - | - |
| 0x106ab0 strtok_r | strtok_r | 39d6bc3ee14a130f/0x9c | - | - |
| 0x106b50 _strtol_r | _strtol_r | de4a03a9a5420df6/0x238 | - | 0x134f48 fn_134f48 |
| 0x106d88 strtol | strtol | 41d09b5e1019c811/0x34 | - | 0x135180 fn_135180 |
| 0x106dc0 __sprint | __sprint | ebba1b7c0bd1c182/0x44 | 0x21e290 __sprint | 0x1351b8 fn_1351b8 |
| 0x106e08 __sbprintf | __sbprintf | 846cdc0430c2ad90/0xb4 | 0x21e2d8 __sbprintf | 0x135200 fn_135200 |
| 0x106ec0 vfiprintf | vfiprintf | cfcd5a5bd4539060/0x78 | 0x21e390 vfprintf | 0x1352b8 fn_1352b8 |
| 0x106f38 _vfiprintf_r | _vfiprintf_r | 22f142b76dcb08d1/0xbcc | - | - |
| 0x107b08 __sprint | __sprint | ebba1b7c0bd1c182/0x44 | 0x21e290 __sprint | 0x1351b8 fn_1351b8 |
| 0x107b50 __sbprintf | __sbprintf | 846cdc0430c2ad90/0xb4 | 0x21e2d8 __sbprintf | 0x135200 fn_135200 |
| 0x107c08 vfprintf | vfiprintf | cfcd5a5bd4539060/0x78 | 0x21e390 vfprintf | 0x1352b8 fn_1352b8 |
| 0x107c80 _vfprintf_r | _vfprintf_r | c9416ec86d0393d3/0x1518 | - | - |
| 0x109198 cvt | cvt | b1dc3750891c2f24/0x1b0 | 0x21f920 cvt | 0x136848 fn_136848 |
| 0x109348 exponent | exponent | 73481f18a2c79f99/0xe0 | 0x21fad0 exponent | 0x1369f8 fn_1369f8 |
| 0x109428 _write_r | _lseek_r | f8895d40977546bd/0x60 | 0x21fbb0 _write_r, 0x221bc0 _lseek_r, 0x222fb0 _read_r | 0x131f18 fn_131f18, 0x133fc0 fn_133fc0, 0x136ad8 fn_136ad8 |
| 0x109488 __swsetup | __swsetup | 93e2ec51b2485a91/0x10c | 0x21fc10 __swsetup | 0x136b38 fn_136b38 |
| 0x10ce90 __divdi3 | __divdi3 | ff4c10eccf0c88d9/0x6ec | 0x228970 __divdi3 | 0x123910 __divdi3 |
| 0x10d580 __default_terminate | __default_terminate | 568153a19605f3da/0x10 | 0x216898 __default_terminate, 0x218858 __default_unexpected__Fv | 0x124000 fn_124000 |
| 0x10d590 __terminate | __terminate | 768c578edbbf6ad9/0x24 | 0x2168a8 __terminate | 0x124010 fn_124010 |
| 0x10d5b8 __throw_type_match | __throw_type_match | 8710a5e01c964d26/0x2c | 0x2168d0 __throw_type_match | 0x124038 fn_124038 |
| 0x10d5e8 __empty | __unwinding_cleanup | ab4ed038f9749a0c/0x8 | 0x1082c0 aiGetBestPointToBeDrivingNow__7Vehicle, 0x112cb0 CheckCollisions__7BurnMan, 0x11dcb8 CheckMinionCombo__5Combo, 0x120020 Death2Init__Fv, 0x12bf78 setupCheapDriving__12FodderDriver, 0x1523b8 saveAnimConfig__10Pedestrian, 0x1524d8 moveForward__10Pedestrianf, 0x159948 prisonShipInitBefore__Fv, 0x171990 updateHudSound__8HudSoundP7Vehicle, 0x171c90 playTankerHornSound__14FinalBossSoundP8_fvector, 0x176568 setACUnitDestroyed__16PrisonLevelSoundi, 0x17d0b0 updateWeaponSound__11WeaponSoundP7Vehicle, 0x18ffe0 uiFadeAmb__Fif, 0x1bdc18 animationSetChain__FR11_animHandleT0, 0x1c2c28 filePrintFileStatus__Fv, 0x1c3698 fileOutputTime__Fv, 0x1c3810 fogInitStats__Fv, 0x1d6a58 ieGsTweakInit__24IncognitoEntertainmentGSv, 0x1d6a60 tweakSetGsStuff__24IncognitoEntertainmentGSv, 0x1e74b8 particleUpdatePickupFX__FP3_csi, 0x1ebf80 plightUpdateLights__Fv, 0x1ec618 readBufDelete__FP7ReadBuf, 0x1ecd68 init__8resetcom, 0x1ecee0 getFileName__8resetcomPc, 0x1ef3b8 terrainTestCollision__Fv, 0x1f6530 terrainUpdateEarthQuake__Fi, 0x1f6538 terrainUpdateDeform__Fi, 0x1f7080 todInitStats__Fv, 0x1f87b8 DeleteEntry__12CTODLinkListi, 0x1f8808 SortList__12CTODLinkList, 0x1fbd18 preloadShellTextureFile__10BlitMasterPCc, 0x1fde98 viewTweakInit__Fv, 0x1fede0 voBufDelete__FP5VoBuf, 0x216900 __empty, 0x217108 __unwinding_cleanup, 0x21d178 __malloc_lock, 0x21d180 __malloc_unlock, 0x226d40 _sceFsSemInit, 0x226d48 _sceFsSemExit, 0x226d58 _sceFsSigSema, 0x226d60 _sceFsIntrSigSema | 0x102b88 fn_102b88, 0x103640 fn_103640, 0x104f48 fn_104f48, 0x1054c0 fn_1054c0, 0x105938 fn_105938, 0x106308 fn_106308, 0x106330 fn_106330, 0x106368 fn_106368, 0x109098 fn_109098, 0x109218 fn_109218, 0x109b70 fn_109b70, 0x113a98 fn_113a98, 0x1187d0 fn_1187d0, 0x11f630 fn_11f630, 0x11fb10 fn_11fb10, 0x1201c0 fn_1201c0, 0x120610 fn_120610, 0x121080 fn_121080, 0x123214 fn_123214, 0x124870 fn_124870, 0x12b4c4 fn_12b4c4, 0x12ba44 fn_12ba44, 0x12c71c fn_12c71c, 0x132f00 fn_132f00, 0x132f08 fn_132f08, 0x132fdc fn_132fdc, 0x1332c4 fn_1332c4, 0x138754 fn_138754, 0x138794 fn_138794, 0x13a794 fn_13a794, 0x149568 fn_149568 |
| 0x10d5f0 new_eh_context | new_eh_context | d0640767f09d8e86/0x54 | 0x216908 new_eh_context | 0x124070 fn_124070 |
| 0x10d648 __get_eh_context | __get_eh_context | 4b2fcb9d88d0ac01/0x24 | 0x216960 __get_eh_context | 0x1240c8 fn_1240c8 |
| 0x10d670 __get_eh_info | __get_eh_info | 57bd03f231cb9ef3/0x28 | 0x216988 __get_eh_info | 0x1240f0 fn_1240f0 |
| 0x10d698 eh_context_initialize | eh_context_initialize | 8c913b7365285ff9/0x28 | 0x2169b0 eh_context_initialize | 0x124118 fn_124118 |
| 0x10d6c0 eh_context_static | eh_context_static | a994d1729e933f31/0x68 | 0x2169d8 eh_context_static | 0x124140 fn_124140 |
| 0x10d728 __get_dynamic_handler_chain | __get_dynamic_handler_chain | da8cdda818a78d8f/0x28 | 0x216a40 __get_dynamic_handler_chain | 0x1241a8 fn_1241a8 |
| 0x10d750 __sjthrow | __sjthrow | 0e41e62aa9f123a6/0x178 | 0x216a68 __sjthrow | - |
| 0x10d8c8 __sjpopnthrow | __sjpopnthrow | eccde9ba67c1f8da/0x118 | 0x216be0 __sjpopnthrow | - |
| 0x10d9e0 __eh_rtime_match | __eh_rtime_match | 90b7ec19434a9562/0x48 | 0x216cf8 __eh_rtime_match | - |
| 0x10da28 __get_eh_table_version | __get_eh_table_version | 89e0f49b3a2ca7d4/0x8 | 0x216d40 __get_eh_table_version | - |
| 0x10da30 __get_eh_table_language | __get_eh_table_language | a9957409058b3f6e/0x8 | 0x216d48 __get_eh_table_language | - |
| 0x10da38 old_find_exception_handler | old_find_exception_handler | 6c01834fd7947f87/0xd8 | 0x216d50 old_find_exception_handler | 0x1244b8 fn_1244b8 |
| 0x10db10 find_exception_handler | find_exception_handler | 9e1b01b9b07f062d/0x144 | 0x216e28 find_exception_handler | 0x124590 fn_124590 |
| 0x10dc58 get_reg_addr | get_reg_addr | b1039b6de7e32102/0x88 | 0x216f70 get_reg_addr | 0x1246d8 fn_1246d8 |
| 0x10dce0 copy_reg | copy_reg | 703f915e9309be1e/0x7c | 0x216ff8 copy_reg | 0x124760 fn_124760 |
| 0x10dd60 next_stack_level | next_stack_level | 53cc8fc87e769145/0x8c | 0x217078 next_stack_level | 0x1247e0 fn_1247e0 |
| 0x10ddf0 __unwinding_cleanup | __unwinding_cleanup | ab4ed038f9749a0c/0x8 | 0x1082c0 aiGetBestPointToBeDrivingNow__7Vehicle, 0x112cb0 CheckCollisions__7BurnMan, 0x11dcb8 CheckMinionCombo__5Combo, 0x120020 Death2Init__Fv, 0x12bf78 setupCheapDriving__12FodderDriver, 0x1523b8 saveAnimConfig__10Pedestrian, 0x1524d8 moveForward__10Pedestrianf, 0x159948 prisonShipInitBefore__Fv, 0x171990 updateHudSound__8HudSoundP7Vehicle, 0x171c90 playTankerHornSound__14FinalBossSoundP8_fvector, 0x176568 setACUnitDestroyed__16PrisonLevelSoundi, 0x17d0b0 updateWeaponSound__11WeaponSoundP7Vehicle, 0x18ffe0 uiFadeAmb__Fif, 0x1bdc18 animationSetChain__FR11_animHandleT0, 0x1c2c28 filePrintFileStatus__Fv, 0x1c3698 fileOutputTime__Fv, 0x1c3810 fogInitStats__Fv, 0x1d6a58 ieGsTweakInit__24IncognitoEntertainmentGSv, 0x1d6a60 tweakSetGsStuff__24IncognitoEntertainmentGSv, 0x1e74b8 particleUpdatePickupFX__FP3_csi, 0x1ebf80 plightUpdateLights__Fv, 0x1ec618 readBufDelete__FP7ReadBuf, 0x1ecd68 init__8resetcom, 0x1ecee0 getFileName__8resetcomPc, 0x1ef3b8 terrainTestCollision__Fv, 0x1f6530 terrainUpdateEarthQuake__Fi, 0x1f6538 terrainUpdateDeform__Fi, 0x1f7080 todInitStats__Fv, 0x1f87b8 DeleteEntry__12CTODLinkListi, 0x1f8808 SortList__12CTODLinkList, 0x1fbd18 preloadShellTextureFile__10BlitMasterPCc, 0x1fde98 viewTweakInit__Fv, 0x1fede0 voBufDelete__FP5VoBuf, 0x216900 __empty, 0x217108 __unwinding_cleanup, 0x21d178 __malloc_lock, 0x21d180 __malloc_unlock, 0x226d40 _sceFsSemInit, 0x226d48 _sceFsSemExit, 0x226d58 _sceFsSigSema, 0x226d60 _sceFsIntrSigSema | 0x102b88 fn_102b88, 0x103640 fn_103640, 0x104f48 fn_104f48, 0x1054c0 fn_1054c0, 0x105938 fn_105938, 0x106308 fn_106308, 0x106330 fn_106330, 0x106368 fn_106368, 0x109098 fn_109098, 0x109218 fn_109218, 0x109b70 fn_109b70, 0x113a98 fn_113a98, 0x1187d0 fn_1187d0, 0x11f630 fn_11f630, 0x11fb10 fn_11fb10, 0x1201c0 fn_1201c0, 0x120610 fn_120610, 0x121080 fn_121080, 0x123214 fn_123214, 0x124870 fn_124870, 0x12b4c4 fn_12b4c4, 0x12ba44 fn_12ba44, 0x12c71c fn_12c71c, 0x132f00 fn_132f00, 0x132f08 fn_132f08, 0x132fdc fn_132fdc, 0x1332c4 fn_1332c4, 0x138754 fn_138754, 0x138794 fn_138794, 0x13a794 fn_13a794, 0x149568 fn_149568 |
| 0x10ddf8 throw_helper | throw_helper | fbc761de56883c5d/0x330 | 0x217110 throw_helper | 0x124878 fn_124878 |
| 0x10e128 __throw | __throw | 9ec41ea241c86c36/0x1dc | 0x217440 __throw | - |
| 0x10e308 __rethrow | __rethrow | 48dad87359694d7f/0x1e4 | 0x217620 __rethrow | - |
| 0x10e4f0 __fixdfdi | __fixdfdi | b492d63f9d4990a4/0x5c | - | - |
| 0x10e550 __fixunsdfdi | __fixunsdfdi | fd6fcd6cf3908d16/0xec | 0x229060 __fixunsdfdi | 0x124fa0 fn_124fa0 |
| 0x10e640 __fixunssfdi | __fixunssfdi | fe602bd70d688915/0xf4 | 0x217878 __fixunssfdi | 0x125090 fn_125090 |
| 0x10e738 __floatdidf | __floatdidf | 821cacca9d4f3623/0x98 | 0x217970 __floatdidf | 0x125188 fn_125188 |
| 0x10e7d0 __moddi3 | __moddi3 | 355e6b84e2618d06/0x668 | 0x229150 __moddi3 | - |
| 0x10ee38 __muldi3 | __muldi3 | 160b40ef4329042a/0x60 | 0x217ae8 __muldi3 | 0x125968 fn_125968 |
| 0x10ee98 __udivdi3 | __udivdi3 | ba5f4edb7f20520c/0x5d0 | 0x2297b8 __udivdi3 | - |
| 0x10f468 __umoddi3 | __umoddi3 | d30424a2eb0bc542/0x540 | 0x229d88 __umoddi3 | - |
| 0x10f9a8 __pack_d | __pack_d | 71df4523c053732f/0x12c | 0x217b48 __pack_d | 0x1264d8 fn_1264d8 |
| 0x10fad8 __unpack_d | __unpack_d | 7a721c49f0b0c08c/0x9c | 0x217c78 __unpack_d | - |
| 0x10fb78 _fpadd_parts | _fpadd_parts | a4bdd9e015866b80/0x240 | 0x217d18 _fpadd_parts | 0x1266a8 fn_1266a8 |
| 0x10fdb8 dpadd | dpadd | 07a3fec62d96119f/0x58 | 0x217f58 dpadd | 0x1268e8 fn_1268e8 |
| 0x10fe10 dpsub | dpsub | 100322ce5bd4fe64/0x64 | 0x217fb0 dpsub | 0x126940 fn_126940 |
| 0x10fe78 dpmul | dpmul | 5c8b626c90e9e7dc/0x2a8 | 0x218018 dpmul | 0x1269a8 fn_1269a8 |
| 0x110120 dpdiv | dpdiv | 57ad1639283df7d3/0x168 | 0x2182c0 dpdiv | - |
| 0x110288 __fpcmp_parts_d | __fpcmp_parts_d | d0e1396536ab34d2/0x114 | 0x218428 __fpcmp_parts_d | 0x126db8 fn_126db8 |
| 0x1103a0 dpcmp | dpcmp | 36bb2df23064c725/0x4c | 0x218540 dpcmp | 0x126ed0 fn_126ed0 |
| 0x1103f0 litodp | litodp | a7112a16a11b5e10/0xb8 | 0x218590 litodp | 0x126f20 fn_126f20 |
| 0x1104a8 dptoli | dptoli | b3e1069736e27839/0x94 | 0x218648 dptoli | 0x126fd8 fn_126fd8 |
| 0x110540 dptoul | dptoul | 1329e2fce4ed4dd6/0xa0 | 0x2186e0 dptoul | 0x127070 fn_127070 |
| 0x1105e0 __negdf2 | __negdf2 | 7629f17784feca92/0x38 | 0x218780 __negdf2 | 0x127110 fn_127110 |
| 0x110618 __make_dp | __make_dp | 1c0cd6c162e5e9f9/0x2c | 0x2187b8 __make_dp | 0x127148 fn_127148 |
| 0x110648 dptofp | dptofp | 303648fb7d8205e0/0x54 | 0x2187e8 dptofp | 0x127178 fn_127178 |
| 0x1106a0 __pack_f | __pack_f | 00f277f67f46aa3a/0x10c | 0x218f98 __pack_f | 0x1271d0 fn_1271d0 |
| 0x1107b0 __unpack_f | __unpack_f | 892069ca77f5f646/0x90 | 0x2190a8 __unpack_f | 0x1272e0 fn_1272e0 |
| 0x110840 _fpadd_parts | _fpadd_parts_2 | 89e0d84a5a10a6cc/0x234 | 0x219138 _fpadd_parts | 0x127370 fn_127370 |
| 0x110a78 fpadd | fpadd | cc4d085f9739e5cf/0x58 | 0x219370 fpadd | 0x1275a8 fn_1275a8 |
| 0x110ad0 fpsub | fpsub | c26852da9c16eb54/0x64 | 0x2193c8 fpsub | 0x127600 fn_127600 |
| 0x110b38 fpmul | fpmul | ccea3d5a5f67dc96/0x1f4 | 0x219430 fpmul | 0x127668 fn_127668 |
| 0x110d30 fpdiv | fpdiv | e7bb8837e9ed125a/0x160 | 0x219628 fpdiv | 0x127860 fn_127860 |
| 0x110e90 __fpcmp_parts_f | __fpcmp_parts_f | f72567843016d2d2/0x114 | 0x219788 __fpcmp_parts_f | 0x1279c0 fn_1279c0 |
| 0x110fa8 fpcmp | fpcmp | 2bd260290a4c41f5/0x4c | 0x2198a0 fpcmp | 0x127ad8 fn_127ad8 |
| 0x110ff8 sitofp | sitofp | 9746988e7e5862f6/0xb8 | 0x2198f0 sitofp | 0x127b28 fn_127b28 |
| 0x1110b0 fptosi | fptosi | 9a4ce5e400e90b9c/0x8c | 0x2199a8 fptosi | 0x127be0 fn_127be0 |
| 0x111140 fptoui | fptoui | 9366df0626e06879/0x98 | 0x219a38 fptoui | 0x127c70 fn_127c70 |
| 0x1111d8 __negsf2 | __negsf2 | 663ec6c622e6f7da/0x38 | 0x219ad0 __negsf2 | 0x127d08 fn_127d08 |
| 0x111210 __make_fp | __make_fp | fb15262d9c35bbad/0x2c | 0x219b08 __make_fp | 0x127d40 fn_127d40 |
| 0x111240 fptodp | fptodp | 1e719d4018c0f1c3/0x40 | 0x219b38 fptodp | 0x127d70 fn_127d70 |
| 0x111280 decode_uleb128 | decode_uleb128 | e810599d7a741e9b/0x44 | 0x219b78 decode_uleb128 | 0x127db0 fn_127db0 |
| 0x1112c8 decode_sleb128 | decode_sleb128 | 4f1b363409de4b62/0x50 | 0x219bc0 decode_sleb128 | 0x127df8 fn_127df8 |
| 0x111318 fde_merge | fde_merge | d1f6760667e02185/0xfc | 0x219c10 fde_merge | 0x127e48 fn_127e48 |
| 0x111418 end_fde_sort | end_fde_sort | 0b854694b2f902f9/0x264 | 0x219d10 end_fde_sort | - |
| 0x111680 count_fdes | count_fdes | 8df00f156130da2c/0x48 | 0x219f78 count_fdes | - |
| 0x1116c8 add_fdes | add_fdes | 3eeaaf52d67e934f/0x88 | 0x219fc0 add_fdes | 0x1281f8 fn_1281f8 |
| 0x111750 frame_init | frame_init | fe3bbeb39053bc55/0x13c | 0x21a048 frame_init | 0x128280 fn_128280 |
| 0x111890 find_fde | find_fde | 5de87473e5a220b2/0xe4 | 0x21a188 find_fde | 0x1283c0 fn_1283c0 |
| 0x111978 extract_cie_info | extract_cie_info | e247b84d1bb9a21e/0x104 | 0x21a270 extract_cie_info | 0x1284a8 fn_1284a8 |
| 0x111a80 execute_cfa_insn | execute_cfa_insn | 391d1371316c66b3/0x398 | 0x21a378 execute_cfa_insn | 0x1285b0 fn_1285b0 |
| 0x111e18 __register_frame_info | __register_frame_info | 43d88f1ff8fcf953/0x28 | 0x21a710 __register_frame_info | 0x128948 fn_128948 |
| 0x111e40 __register_frame | __register_frame | 28307d3d57afca1b/0x30 | 0x21a738 __register_frame, 0x21a790 __register_frame_table | 0x128970 fn_128970 |
| 0x111e70 __register_frame_info_table | __register_frame_info_table | 81c567fbe6a5f3e6/0x28 | 0x21a768 __register_frame_info_table | 0x1289a0 fn_1289a0 |
| 0x111e98 __register_frame_table | __register_frame | 28307d3d57afca1b/0x30 | 0x21a738 __register_frame, 0x21a790 __register_frame_table | 0x128970 fn_128970 |
| 0x111ec8 __deregister_frame_info | __deregister_frame_info | 8382cfa0a62362f1/0x78 | 0x21a7c0 __deregister_frame_info | 0x1289f8 fn_1289f8 |
| 0x111f40 __deregister_frame | __deregister_frame | 3a4e2b7136009385/0x20 | 0x21a838 __deregister_frame | 0x128a70 fn_128a70 |
| 0x111f60 __frame_state_for | __frame_state_for | 619f6d1d388d447e/0x1d8 | 0x21a858 __frame_state_for | 0x128a90 fn_128a90 |
| 0x112138 fde_split | fde_split | 651111d10e8bedcd/0x174 | 0x21aa30 fde_split | 0x128c68 fn_128c68 |
| 0x112c08 sceGsSetDefDBuff | sceGsSetDefDBuff | 1fe44f60ce713a15/0x298 | - | - |
| 0x119658 __ieee754_atan2 | __ieee754_atan2 | 016ab4867a448560/0x334 | - | - |
| 0x119990 __ieee754_rem_pio2 | __ieee754_rem_pio2 | 4d93e601dfe8e5d2/0x51c | - | - |
| 0x119eb0 __ieee754_sqrt | __ieee754_sqrt | b4a91e05953dbeab/0x304 | 0x2143e8 __ieee754_sqrt | - |
| 0x11a1b8 __ieee754_acosf | __ieee754_acosf | 5972f332204c0cf3/0x430 | - | - |
| 0x11a5e8 __ieee754_atan2f | __ieee754_atan2f | d8a97d03f37c88dd/0x2e8 | 0x2146f0 __ieee754_atan2f | 0x12b188 fn_12b188 |
| 0x11acb0 __ieee754_sqrtf | __ieee754_sqrtf | a18cd94e0d4c4509/0x138 | 0x215648 __ieee754_sqrtf | - |
| 0x11ade8 __kernel_cos | __kernel_cos | bf38f871d380c4c6/0x24c | - | - |
| 0x11b038 __kernel_rem_pio2 | __kernel_rem_pio2 | 7a179c1a18115b19/0xb68 | - | - |
| 0x11bba0 __kernel_sin | __kernel_sin | d2873384272c59b3/0x1d4 | - | - |
| 0x11bd78 __kernel_cosf | __kernel_cosf | 21f7cdf9cf3656ec/0x158 | 0x215780 __kernel_cosf | - |
| 0x11bed0 __kernel_rem_pio2f | __kernel_rem_pio2f | 9f92d9cdabfb514f/0x94c | 0x2158d8 __kernel_rem_pio2f | 0x12c950 fn_12c950 |
| 0x11c820 __kernel_sinf | __kernel_sinf | 520aeb7010c81936/0x104 | 0x216228 __kernel_sinf | 0x12d2a0 __kernel_sinf |
| 0x11c928 __kernel_tanf | __kernel_tanf | fdbef7a090c49f7c/0x294 | - | - |
| 0x11cbc0 atan | atan | 607a76e925f3f65e/0x40c | - | - |
| 0x11cfd0 cos | cos | 00c49c31776debd1/0x108 | - | - |
| 0x11d0d8 fabs | fabs | a7c99fa2d48c7a1c/0x34 | - | - |
| 0x11d110 floor | floor | 8287bbaedf88e79a/0x1d8 | - | - |
| 0x11d2e8 matherr | matherr | 316de4032b05dfbd/0x24 | 0x216368 matherr | 0x12d6c0 fn_12d6c0 |
| 0x11d310 sin | sin | 7de7cc6409786684/0xf4 | - | - |
| 0x11d408 atanf | atanf | aec6382155833472/0x2a8 | 0x213530 atanf | - |
| 0x11d6b0 cosf | cosf | fdd8e59e2885aa76/0xe8 | 0x2138b0 cosf | 0x12dbc0 fn_12dbc0 |
| 0x11d798 fabsf | fabsf | 0d9d2fd267737e52/0x1c | 0x213998 fabsf | 0x12dca8 fn_12dca8 |
| 0x11d7b8 floorf | floorf | 5b5a4e4b48dc2ea7/0xe4 | 0x2139b8 floorf | 0x12dcf0 fn_12dcf0 |
| 0x11d8a0 sinf | sinf | 7cd6c1e7c6bdc2b0/0xf0 | 0x213aa0 sinf | 0x12df60 fn_12df60 |
| 0x11d990 tanf | tanf | 3b384fcbd2ad12db/0x88 | - | - |
| 0x11da18 atan2 | atan2 | 3dc0773d46a8d5b8/0x118 | - | - |
| 0x11db30 sqrt | sqrt | f6a7e76ea7f7223d/0x10c | 0x213b90 sqrt | - |
| 0x11dc40 acosf | acosf | ad0fc9b4f10a7ada/0xfc | - | 0x12e0d8 fn_12e0d8, 0x12e1d8 fn_12e1d8 |
| 0x11dd40 atan2f | atan2f | fa30a736a43f862f/0x128 | 0x213ca0 atan2f | 0x12e2d8 fn_12e2d8 |
| 0x11de68 sqrtf | sqrtf | b00ebbf171352093/0x114 | 0x2142d0 sqrtf | - |

## Sony SDK 2.1.x system libraries: `sdk_2110.cpp`

| DC | routine | signature | TMB | VP2S |
|---|---|---|---|---|
| 0x109598 CB_DelayTh | CB_DelayTh | b7761d26854fad08/0x8 | 0x2107b8 CB_DelayTh | - |
| 0x1095a0 sceCdDelayThread | sceCdDelayThread | 9e458043f7c87a57/0x68 | 0x2107c0 sceCdDelayThread | - |
| 0x109648 cd_callback | cd_callback | f6ab4083647095c5/0xb0 | 0x210868 cd_callback | - |
| 0x1096f8 _Cdvd_cbLoop | _Cdvd_cbLoop | 40f96ac02182a096/0xc8 | 0x210918 _Cdvd_cbLoop | - |
| 0x109898 cd_read_intr | cd_read_intr | b0785df641118ba3/0xa0 | 0x210ab8 cd_read_intr | - |
| 0x109938 cmd_sem_init | cmd_sem_init | 3189430a7774f77a/0x94 | 0x210b58 cmd_sem_init | - |
| 0x1099d0 cdvd_exit | cdvd_exit | a0b2a8f24cc0b651/0x68 | 0x210bf0 cdvd_exit | - |
| 0x109a38 sceCdIntToPos | sceCdIntToPos | 3084f38b019dc0a1/0xc8 | 0x210c58 sceCdIntToPos | - |
| 0x109b00 sceCdPosToInt | sceCdPosToInt | 52c97e988ff086ee/0x60 | 0x210d20 sceCdPosToInt | - |
| 0x109b60 PowerOffCB | PowerOffCB | 9767f1c3bb309415/0x148 | 0x210d80 PowerOffCB | - |
| 0x109f98 ncmd_prechk | ncmd_prechk | 5c79cc3bd0b0cd90/0x170 | 0x2111b8 ncmd_prechk, 0x212060 scmd_prechk | - |
| 0x10a1d0 sceCdReadChain | sceCdReadChain | af82224475a70a7f/0x2f0 | - | - |
| 0x10a7d8 sceCdGetToc | sceCdGetToc | 3420d2f72dfa830f/0x290 | 0x2119e0 sceCdGetToc | - |
| 0x10ab50 sceCdStandby | sceCdStandby | b82e027daa20c34f/0xc0 | - | - |
| 0x10ac10 sceCdStop | sceCdStop | 2bdea39a9db80cf4/0xc4 | - | - |
| 0x10acd8 sceCdPause | sceCdPause | 250647f9fe025261/0xc0 | - | - |
| 0x10aea0 scmd_prechk | ncmd_prechk | 5c79cc3bd0b0cd90/0x170 | 0x2111b8 ncmd_prechk, 0x212060 scmd_prechk | - |
| 0x10b790 _sceCdRI | _sceCdRI | 6534c0f86753e216/0xd8 | 0x212950 _sceCdRI | - |
| 0x10b868 _sceCdRM | _sceCdRM | dd0f462232799d7b/0xe8 | 0x212a28 _sceCdRM | - |
| 0x10ba10 sceCdChangeThreadPriority | sceCdChangeThreadPriority | bef652de4c928d5e/0xbc | 0x212bd0 sceCdChangeThreadPriority | - |
| 0x10bbc8 sceCdApplyNCmd | sceCdApplyNCmd | 4b5c8294bfdc3387/0x200 | 0x212d88 sceCdApplyNCmd | - |
| 0x10bdc8 sceCdTrayReq | sceCdTrayReq | 17ba0ab1fcfb0a02/0xe4 | 0x212f88 sceCdTrayReq | - |
| 0x10bf18 sceCdStSeekF | sceCdStSeekF | a7e3a997d8d097b0/0x2c | 0x2130d8 sceCdStSeekF | - |
| 0x10bf48 sceCdStSeek | sceCdStSeek | 15f57606de325cf5/0x2c | 0x213108 sceCdStSeek | - |
| 0x10c1c8 sceCdStStat | sceCdStStat | b8899aa1203cc9eb/0x48 | 0x213388 sceCdStStat | - |
| 0x10c210 sceCdStream | sceCdStream | d956ed8a44bf1d16/0x160 | 0x2133d0 sceCdStream | - |
| 0x10c370 memclr | memclr | 592595bc3d7f693a/0x34 | - | 0x1231e8 memclr |
| 0x10c4b0 sceDmaDebug | sceDmaDebug | 72f0d84d64d2b395/0x10 | 0x218868 set_terminate__FPFv_v, 0x218878 set_unexpected__FPFv_v, 0x21aba8 set_new_handler__FPFv_v | - |
| 0x10cc48 sceDmaSendM | sceDmaSendM | d47415ff9013ab69/0xc | 0x144fb0 JunkyardUpdate__Fv, 0x144fc0 junkyardUnlockCar__Fv, 0x144fd0 junkyardCleanupOnShutdown__Fv, 0x159910 unlockCar__6Prison, 0x187090 _GLOBAL_$I$gShipHasDocked, 0x187500 SuburbUnlockCar__Fv, 0x187510 suburbCleanupOnShutdown__Fv, 0x1c01c0 _GLOBAL_$I$__Q27CsColor4Data, 0x209e10 _sequenceScalableExtension, 0x209e20 _unknown_extension, 0x209e30 _pictureSpatialScalableExtension, 0x209e40 _pictureTemporalScalableExtension | - |
| 0x10cdf0 sceDmaSyncN | sceDmaSyncN | 1eea7983544f75c8/0x24 | - | - |
| 0x10ce18 sceDmaLastSyncTime | sceDmaSendM | d47415ff9013ab69/0xc | 0x144fb0 JunkyardUpdate__Fv, 0x144fc0 junkyardUnlockCar__Fv, 0x144fd0 junkyardCleanupOnShutdown__Fv, 0x159910 unlockCar__6Prison, 0x187090 _GLOBAL_$I$gShipHasDocked, 0x187500 SuburbUnlockCar__Fv, 0x187510 suburbCleanupOnShutdown__Fv, 0x1c01c0 _GLOBAL_$I$__Q27CsColor4Data, 0x209e10 _sequenceScalableExtension, 0x209e20 _unknown_extension, 0x209e30 _pictureSpatialScalableExtension, 0x209e40 _pictureTemporalScalableExtension | - |
| 0x10ce68 sceDmaCallback | sceDmaSyncN | 1eea7983544f75c8/0x24 | - | - |
| 0x1123c0 sceGsGetGParam | _localeconv_r | 69cfc1b3f9063fcc/0xc | 0x1d5068 hierGetBigBufAddr__Fv, 0x1d6198 hoserGetHoserInfo__Fv, 0x1eb318 plightGetParaLight__Fv, 0x1ec2b8 plightGetPktPtr__Fv, 0x1fc520 getLoadbarPacket__Fv, 0x201d60 ctxGetDefaultGSCtx__Fv, 0x2034c0 sceGsGetGParam, 0x21abc8 what__C9bad_alloc, 0x221b58 _localeconv_r, 0x225688 sceSifGetDataTable | 0x10d0f0 fn_10d0f0, 0x121cc0 fn_121cc0, 0x131eb0 fn_131eb0 |
| 0x112768 sceGszbufaddr | sceGszbufaddr | a623384f18b16eca/0xc8 | 0x204db8 sceGszbufaddr | 0x122220 sceGszbufaddr |
| 0x112ea0 sceGsSwapDBuff | sceGsSwapDBuff | 134f5901e18e9709/0x5c | - | - |
| 0x113e48 sceGsSetHalfOffset | sceGsSetHalfOffset | 5491bf3ad0b993ec/0x88 | 0x204ac8 sceGsSetHalfOffset, 0x204d30 sceGsSetHalfOffset2 | 0x122db8 fn_122db8, 0x123020 fn_123020 |
| 0x113f00 RFU000_FullReset | RFU000_FullReset | 89da920f8005d16b/0x10 | 0x223180 RFU000_FullReset | - |
| 0x113f30 RFU003 | RFU003 | 783dbee04721e20c/0x10 | 0x2231b0 RFU003 | - |
| 0x113f40 Exit | Exit | bfec52c137ac5407/0x10 | 0x2231c0 Exit | 0x136e00 _Exit |
| 0x113f50 RFU005 | RFU005 | e0e827f117f47ee6/0x10 | 0x2231d0 RFU005 | - |
| 0x113f60 LoadExecPS2 | LoadExecPS2 | acb81993d6437629/0x10 | 0x2231e0 LoadExecPS2 | 0x136e20 _LoadExecPS2 |
| 0x113f70 ExecPS2 | ExecPS2 | d5117b9c4cf743f8/0x10 | 0x2231f0 ExecPS2 | - |
| 0x113f80 RFU008 | RFU008 | c41ccfcbe17d0953/0x10 | 0x223200 RFU008 | - |
| 0x113f90 RFU009 | RFU009 | 64b59fea2bed8762/0x10 | 0x223210 RFU009 | - |
| 0x113fa0 AddSbusIntcHandler | AddSbusIntcHandler | 59cdd26dbe4510e5/0x10 | 0x223220 AddSbusIntcHandler | - |
| 0x113fb0 RemoveSbusIntcHandler | RemoveSbusIntcHandler | a320fa9c0134de74/0x10 | 0x223230 RemoveSbusIntcHandler | - |
| 0x113fc0 Interrupt2Iop | Interrupt2Iop | f98411885fdb1e0f/0x10 | 0x223240 Interrupt2Iop | - |
| 0x113fd0 SetVTLBRefillHandler | SetVTLBRefillHandler | 0c75e2a20b4fe92e/0x10 | 0x223250 SetVTLBRefillHandler | 0x136e90 SetVTLBRefillHandler |
| 0x113fe0 SetVCommonHandler | SetVCommonHandler | c82d538046a9cbd1/0x10 | 0x223260 SetVCommonHandler | - |
| 0x113ff0 SetVInterruptHandler | SetVInterruptHandler | 19e1fb8b67b85aa0/0x10 | 0x223270 SetVInterruptHandler | - |
| 0x114180 iTerminateThread | iTerminateThread | e06890da10b854ec/0x10 | 0x223400 iTerminateThread | 0x137040 iTerminateThread |
| 0x114190 DisableDispatchThread | DisableDispatchThread | faa2c761dc368cd8/0x10 | 0x223410 DisableDispatchThread | - |
| 0x1141a0 EnableDispatchThread | EnableDispatchThread | 9f6c148ad077c033/0x10 | 0x223420 EnableDispatchThread | - |
| 0x1142a0 _iSuspendThread | _iSuspendThread | b0d340e5cff9c57e/0x10 | 0x223520 _iSuspendThread | 0x137160 _iSuspendThread |
| 0x1142c0 iResumeThread | iResumeThread | 53fd90b68911ef78/0x10 | 0x223540 iResumeThread | - |
| 0x1142d0 JoinThread | JoinThread | dbdeb7eb66e37644/0x10 | 0x223550 JoinThread | - |
| 0x1142e0 RFU060 | RFU060 | 9d6a96e25bb818df/0x10 | 0x223560 RFU060 | - |
| 0x1142f0 RFU061 | RFU061 | 3b7d222a204ee3fe/0x10 | 0x223570 RFU061 | - |
| 0x114310 RFU063 | RFU063 | 72317bf450bfe7b0/0x10 | 0x223590 RFU063 | - |
| 0x1143b0 RFU073 | RFU073 | 9d5416b291ba9722/0x10 | 0x223630 RFU073 | - |
| 0x1143e0 GetGsHParam | GetGsHParam | 32228850c5a82dcf/0x10 | 0x223660 GetGsHParam | - |
| 0x1143f0 GetGsVParam | GetGsVParam | 4514596a711cf8ee/0x10 | 0x223670 GetGsVParam | - |
| 0x114400 SetGsHParam | SetGsHParam | 00cbca48ac76db91/0x10 | 0x223680 SetGsHParam | - |
| 0x114410 SetGsVParam | SetGsVParam | 52807253cd856a60/0x10 | 0x223690 SetGsVParam | - |
| 0x114420 RFU080_CreateEventFlag | RFU080_CreateEventFlag | 1fe781685c86c21b/0x10 | 0x2236a0 RFU080_CreateEventFlag | - |
| 0x114430 RFU081_DeleteEventFlag | RFU081_DeleteEventFlag | 0034165a8df1f36a/0x10 | 0x2236b0 RFU081_DeleteEventFlag | - |
| 0x114440 RFU082_SetEventFlag | RFU082_SetEventFlag | 05830f4a3047fa2d/0x10 | 0x2236c0 RFU082_SetEventFlag | - |
| 0x114450 RFU083_iSetEventFlag | RFU083_iSetEventFlag | 337aefa6f1de1d83/0x10 | 0x2236d0 RFU083_iSetEventFlag | - |
| 0x114460 RFU084_ClearEventFlag | RFU084_ClearEventFlag | 97d9c943d6531577/0x10 | 0x2236e0 RFU084_ClearEventFlag | - |
| 0x114470 RFU085_iClearEventFlag | RFU085_iClearEventFlag | c67ec9154485b3ad/0x10 | 0x2236f0 RFU085_iClearEventFlag | - |
| 0x114480 RFU086_WaitEvnetFlag | RFU086_WaitEvnetFlag | a58c511a6ad40899/0x10 | 0x223700 RFU086_WaitEvnetFlag | 0x140c58 RFU086_WaitEvnetFlag |
| 0x114490 RFU087_PollEvnetFlag | RFU087_PollEvnetFlag | eedf7948adc3d628/0x10 | 0x223710 RFU087_PollEvnetFlag | - |
| 0x1144a0 RFU088_iPollEvnetFlag | RFU088_iPollEvnetFlag | 1b4b48b610dddc5e/0x10 | 0x223720 RFU088_iPollEvnetFlag | - |
| 0x1144b0 RFU089_ReferEventFlagStatus | RFU089_ReferEventFlagStatus | 649659632c0bff52/0x10 | 0x223730 RFU089_ReferEventFlagStatus | - |
| 0x1144c0 RFU090_iReferEventFlagStatus | RFU090_iReferEventFlagStatus | f7f49fd3adfd15d8/0x10 | 0x223740 RFU090_iReferEventFlagStatus | - |
| 0x1144d0 RFU091 | RFU091 | 72acf141c1bcdea4/0x10 | 0x223750 RFU091 | 0x140b50 RFU091, 0x141608 RFU091, 0x141a28 RFU091 |
| 0x1144e0 EnableIntcHandler | EnableIntcHandler | fab9c8ebd28a71bf/0x10 | 0x223760 EnableIntcHandler | - |
| 0x1144f0 iEnableIntcHandler | iEnableIntcHandler | 6d799f6eb602b11a/0x10 | 0x223770 iEnableIntcHandler | - |
| 0x114500 DisableIntcHandler | DisableIntcHandler | e30e5b3a3765cede/0x10 | 0x223780 DisableIntcHandler | - |
| 0x114510 iDisableIntcHandler | iDisableIntcHandler | 8fbb16b3f7a31695/0x10 | 0x223790 iDisableIntcHandler | - |
| 0x114520 EnableDmacHandler | EnableDmacHandler | d06f8cd624e70501/0x10 | 0x2237a0 EnableDmacHandler | - |
| 0x114530 iEnableDmacHandler | iEnableDmacHandler | 61cd0b3175589024/0x10 | 0x2237b0 iEnableDmacHandler | - |
| 0x114540 DisableDmacHandler | DisableDmacHandler | 19c2b50467d6d290/0x10 | 0x2237c0 DisableDmacHandler | - |
| 0x114550 iDisableDmacHandler | iDisableDmacHandler | e7cd34f44f2c3067/0x10 | 0x2237d0 iDisableDmacHandler | - |
| 0x114560 KSeg0 | KSeg0 | 64494649f0c6888b/0x10 | 0x2237e0 KSeg0 | - |
| 0x114590 GetCop0 | GetCop0 | 9cee7a2158272b2c/0x10 | 0x223810 GetCop0 | - |
| 0x1145b0 CpuConfig | CpuConfig | c0a5d51b2b0b3cc9/0x10 | 0x223830 CpuConfig | - |
| 0x1145c0 iGetCop0 | iGetCop0 | 3b7487f35d42642f/0x10 | 0x223840 iGetCop0 | - |
| 0x1145e0 iCpuConfig | iCpuConfig | 5107344c288c7308/0x10 | 0x223860 iCpuConfig | - |
| 0x1145f0 sceSifStopDma | sceSifStopDma | b70eb62355fca514/0x10 | 0x223870 sceSifStopDma | 0x1374b0 sceSifStopDma |
| 0x114600 SetCPUTimerHandler | SetCPUTimerHandler | 0d71cd0fb4a2e4af/0x10 | 0x223880 SetCPUTimerHandler | - |
| 0x114610 SetCPUTimer | SetCPUTimer | 20639e296017afce/0x10 | 0x223890 SetCPUTimer | - |
| 0x114680 SetPgifHandler | SetPgifHandler | a7534cbc3b3ba18d/0x10 | 0x223900 SetPgifHandler | - |
| 0x1146a0 RFU116 | RFU116 | 39aa06b5e146bcd7/0x10 | 0x223920 RFU116 | 0x140b60 RFU116_SetSyscall, 0x141548 RFU116_SetSyscall, 0x1415b0 RFU116_SetSyscall, 0x141770 RFU116_SetSyscall, 0x1419d0 RFU116_SetSyscall |
| 0x1146b0 print | print | 82991edc23069e36/0x10 | 0x223930 print | - |
| 0x1146d0 isceSifDmaStat | isceSifDmaStat | 24977d6a96365b9c/0x10 | 0x223950 isceSifDmaStat | - |
| 0x1146f0 isceSifSetDma | isceSifSetDma | 7a42e45a3073841f/0x10 | 0x223970 isceSifSetDma | 0x1375b0 isceSifSetDma |
| 0x114720 sceSifSetReg | sceSifSetReg | 066696d536ffa6b2/0x10 | 0x2239a0 sceSifSetReg | 0x1375e0 sceSifSetReg |
| 0x114730 sceSifGetReg | sceSifGetReg | 156c0d8c2a054a75/0x10 | 0x2239b0 sceSifGetReg | 0x1375f0 sceSifGetReg |
| 0x114740 ExecOSD | ExecOSD | 5ebf35ba6cf51804/0x10 | 0x2239c0 ExecOSD | 0x137600 _ExecOSD |
| 0x114760 PSMode | PSMode | be5d9ff9266085be/0x10 | 0x2239e0 PSMode | - |
| 0x114770 MachineType | MachineType | abbed19513e1bbe1/0x10 | 0x2239f0 MachineType | - |
| 0x114790 sceResetttyinit | sceResetttyinit | 17a375ed67c39f83/0xc | 0x1bc568 snd_SendCache, 0x223a10 sceResetttyinit | - |
| 0x1147a0 VSync | VSync | 69a48fc829702b7f/0x40 | 0x223a20 VSync | - |
| 0x1147e0 VSync2 | VSync2 | 61675c64f98fc005/0x60 | - | - |
| 0x114840 write | write | d1e16623f5588a4f/0x7c | 0x223ac0 write | 0x1377a8 write |
| 0x1148c0 read | read | 092c13a4cb78d9d3/0x74 | 0x223b40 read | 0x137828 read |
| 0x114938 open | unlink | 2eb29013dac24cf0/0x28 | 0x223bb8 open, 0x223cf8 stat, 0x223d20 unlink | 0x1378a0 fn_1378a0, 0x1379e0 fn_1379e0, 0x137a08 fn_137a08 |
| 0x114960 close | ioctl | 4eb890e7542110cc/0x8 | 0x223be0 close, 0x223be8 ioctl, 0x223bf0 lseek | 0x1378c8 fn_1378c8, 0x1378d8 fn_1378d8, 0x142a24 fn_142a24 |
| 0x114968 ioctl | ioctl | 4eb890e7542110cc/0x8 | 0x223be0 close, 0x223be8 ioctl, 0x223bf0 lseek | 0x1378c8 fn_1378c8, 0x1378d8 fn_1378d8, 0x142a24 fn_142a24 |
| 0x114970 lseek | ioctl | 4eb890e7542110cc/0x8 | 0x223be0 close, 0x223be8 ioctl, 0x223bf0 lseek | 0x1378c8 fn_1378c8, 0x1378d8 fn_1378d8, 0x142a24 fn_142a24 |
| 0x114978 sbrk | sbrk | e5632774700c7a3e/0xa8 | - | - |
| 0x114a20 isatty | isatty | bb33ad28ddc0b1a3/0x8 | 0x2089a0 sceMpegDelete, 0x223ca8 isatty, 0x223cc8 getpid | 0x126dd8 fn_126dd8, 0x1279e0 fn_1279e0, 0x137990 fn_137990, 0x1379b0 fn_1379b0, 0x13b35c fn_13b35c |
| 0x114a28 fstat | fstat | edc2354e021fdbcd/0x14 | 0x223cb0 fstat | 0x137998 fn_137998 |
| 0x114a40 getpid | isatty | bb33ad28ddc0b1a3/0x8 | 0x2089a0 sceMpegDelete, 0x223ca8 isatty, 0x223cc8 getpid | 0x126dd8 fn_126dd8, 0x1279e0 fn_1279e0, 0x137990 fn_137990, 0x1379b0 fn_1379b0, 0x13b35c fn_13b35c |
| 0x114a48 kill | kill | edb26fef80bf3d4b/0x28 | 0x223cd0 kill | 0x1379b8 fn_1379b8 |
| 0x114a70 stat | unlink | 2eb29013dac24cf0/0x28 | 0x223bb8 open, 0x223cf8 stat, 0x223d20 unlink | 0x1378a0 fn_1378a0, 0x1379e0 fn_1379e0, 0x137a08 fn_137a08 |
| 0x114a98 unlink | unlink | 2eb29013dac24cf0/0x28 | 0x223bb8 open, 0x223cf8 stat, 0x223d20 unlink | 0x1378a0 fn_1378a0, 0x1379e0 fn_1379e0, 0x137a08 fn_137a08 |
| 0x114ac0 putnum | putnum | 45ff4f59cbe946d9/0x54 | 0x223d48 putnum | - |
| 0x114b18 get_mem_info | get_mem_info | 1713ae2d75e7c8ec/0x14 | 0x223da0 get_mem_info | - |
| 0x114b30 _sceSDC | _sceSDC | bbf16fcb2ee8ed65/0xa4 | 0x223db8 _sceSDC | 0x137a30 _sceSDC |
| 0x114bd8 SyncDCache | SyncDCache | fac6f0e14f89481d/0x74 | 0x223e60 SyncDCache, 0x223f98 InvalidDCache | - |
| 0x114c50 iSyncDCache | iSyncDCache | 3bc8bda337b6a0d9/0x14 | 0x223ed8 iSyncDCache, 0x224010 iInvalidDCache | - |
| 0x114c68 _sceIDC | _sceIDC | fe51f12ada15892d/0xa4 | 0x223ef0 _sceIDC | 0x137b70 _sceIDC |
| 0x114d10 InvalidDCache | SyncDCache | fac6f0e14f89481d/0x74 | 0x223e60 SyncDCache, 0x223f98 InvalidDCache | - |
| 0x114d88 iInvalidDCache | iSyncDCache | 3bc8bda337b6a0d9/0x14 | 0x223ed8 iSyncDCache, 0x224010 iInvalidDCache | - |
| 0x1150d8 topThread | topThread | ec88d6904d863b8f/0xac | - | - |
| 0x115328 iSuspendThread | iSuspendThread | 0ef2324b773586f2/0x7c | - | - |
| 0x115560 kputs | kputs | 36e063e07e6d06f8/0x24 | 0x228948 kputs | 0x1386d0 fn_1386d0 |
| 0x115588 QueueInit | QueueInit | 87c044f9864b8ff0/0x24 | 0x2246c0 QueueInit | 0x1386f8 fn_1386f8 |
| 0x1155b0 QueuePeekWriteDone | QueuePeekWriteDone | 50eaae8b1ff3abc9/0x3c | 0x2246e8 QueuePeekWriteDone | 0x138720 fn_138720 |
| 0x1155f0 QueuePeekReadDone | QueuePeekReadDone | 6c7076c898405296/0x3c | 0x224728 QueuePeekReadDone | 0x138760 fn_138760 |
| 0x115aa8 kputchar | kputchar | 31889ed9a24f655a/0x38 | 0x224be0 kputchar | 0x138c40 fn_138c40 |
| 0x115ae0 deci2Putchar | deci2Putchar | 0477e650db4cf0fa/0xb0 | 0x224c18 deci2Putchar | 0x138c78 fn_138c78 |
| 0x115b90 serialPutchar | serialPutchar | 73e011d003c704c8/0x34 | 0x224cc8 serialPutchar | 0x138d28 fn_138d28 |
| 0x115bc8 ftoi | ftoi | 9e0380c3d370faeb/0x90 | 0x224d00 ftoi | 0x138d60 fn_138d60 |
| 0x115c58 itof | itof | 4d5e52ef32ace835/0xc8 | 0x224d90 itof | - |
| 0x115d20 printfloat | printfloat | 4ce6aa78e4d908c8/0x168 | 0x224e58 printfloat | - |
| 0x115e88 _printf | _printf | a36cb40d2040c364/0x5c8 | 0x224fc0 _printf | - |
| 0x116450 kprintf | kprintf | aa56924ca1f79b6c/0x38 | 0x225588 kprintf | - |
| 0x1164e8 _set_sreg | _set_sreg | b20caa57b4055815/0x1c | 0x225620 _set_sreg | - |
| 0x116508 _change_addr | _change_addr | a8b393b7fa8b692c/0xc | 0x225640 _change_addr | - |
| 0x116550 sceSifGetDataTable | _localeconv_r | 69cfc1b3f9063fcc/0xc | 0x1d5068 hierGetBigBufAddr__Fv, 0x1d6198 hoserGetHoserInfo__Fv, 0x1eb318 plightGetParaLight__Fv, 0x1ec2b8 plightGetPktPtr__Fv, 0x1fc520 getLoadbarPacket__Fv, 0x201d60 ctxGetDefaultGSCtx__Fv, 0x2034c0 sceGsGetGParam, 0x21abc8 what__C9bad_alloc, 0x221b58 _localeconv_r, 0x225688 sceSifGetDataTable | 0x10d0f0 fn_10d0f0, 0x121cc0 fn_121cc0, 0x131eb0 fn_131eb0 |
| 0x116838 sceSifSetCmdBuffer | sceSifSetCmdBuffer | 89ab0d78e391f04f/0x18 | 0x225970 sceSifSetCmdBuffer | 0x13a2f8 fn_13a2f8 |
| 0x116850 sceSifSetSysCmdBuffer | sceSifSetSysCmdBuffer | c939934fe8d58b87/0x18 | 0x225988 sceSifSetSysCmdBuffer | - |
| 0x116868 sceSifAddCmdHandler | sceSifAddCmdHandler | 68a3b21342be5d6c/0x2c | 0x2259a0 sceSifAddCmdHandler | - |
| 0x116898 sceSifRemoveCmdHandler | sceSifRemoveCmdHandler | f3468ce8c7aa15df/0x28 | 0x2259d0 sceSifRemoveCmdHandler | - |
| 0x1168c0 _sceSifSendCmd | _sceSifSendCmd | 533878266b46afc6/0x134 | 0x2259f8 _sceSifSendCmd | 0x13a3f0 _sceSifSendCmd |
| 0x1169f8 sceSifSendCmd | sceSifSendCmd | 4dc013d84d9c1b93/0x3c | 0x225b30 sceSifSendCmd | 0x13a528 sceSifSendCmd |
| 0x116a38 isceSifSendCmd | isceSifSendCmd | 27e386f2ce702be6/0x3c | 0x225b70 isceSifSendCmd | 0x13a568 fn_13a568 |
| 0x116a78 _sceSifCmdIntrHdlr | _sceSifCmdIntrHdlr | 65391a6b4be7b154/0x120 | 0x225bb0 _sceSifCmdIntrHdlr | - |
| 0x116e30 _sceRpcGetPacket | _sceRpcGetPacket | d8a939300807f40e/0xa4 | 0x225f68 _sceRpcGetPacket | - |
| 0x116ed8 _sceRpcFreePacket | _sceRpcFreePacket | ebb9cf66eb998a22/0x1c | 0x226010 _sceRpcFreePacket | 0x13aa10 fn_13aa10 |
| 0x116ef8 _sceRpcGetFPacket | _sceRpcGetFPacket | 0e08e1d690eb56e2/0x30 | 0x226030 _sceRpcGetFPacket | 0x13aa30 _sceRpcGetFPacket |
| 0x116f28 _sceRpcGetFPacket2 | _sceRpcGetFPacket2 | a9faf6881806450f/0x40 | 0x226060 _sceRpcGetFPacket2 | 0x13aa60 _sceRpcGetFPacket2 |
| 0x116f68 _request_end | _request_end | 47ce96c50454fc68/0xb4 | 0x2260a0 _request_end | - |
| 0x117020 _request_rdata | _request_rdata | 090dca853fdb04dc/0x60 | 0x226158 _request_rdata | - |
| 0x1171d8 _search_svdata | _search_svdata | 2361a0cecd0f9346/0x4c | 0x226310 _search_svdata | 0x13ade8 fn_13ade8 |
| 0x117228 _request_bind | _request_bind | cad315be17eec40d/0xb0 | 0x226360 _request_bind | - |
| 0x117418 _request_call | _request_call | a9499401fcec030c/0x8c | 0x226550 _request_call | - |
| 0x1176d8 sceSifSetRpcQueue | sceSifSetRpcQueue | aea74727d0e06215/0x90 | 0x226810 sceSifSetRpcQueue | - |
| 0x117768 sceSifRegisterRpc | sceSifRegisterRpc | 2199a353c033e4da/0x90 | 0x2268a0 sceSifRegisterRpc | - |
| 0x1177f8 sceSifRemoveRpc | sceSifRemoveRpc | f07c1ffb2ffa2c41/0x7c | 0x226930 sceSifRemoveRpc | - |
| 0x117878 sceSifRemoveRpcQueue | sceSifRemoveRpcQueue | 8ab58e0142cff7d7/0x84 | 0x2269b0 sceSifRemoveRpcQueue | - |
| 0x117900 sceSifGetNextRequest | sceSifGetNextRequest | 02ceb884470a4399/0x4c | 0x226a38 sceSifGetNextRequest | - |
| 0x117950 sceSifExecRequest | sceSifExecRequest | 8c2804c140c461e5/0x1dc | 0x226a88 sceSifExecRequest | - |
| 0x117b30 sceSifRpcLoop | sceSifRpcLoop | 2b914bd43445dafa/0x40 | 0x226c68 sceSifRpcLoop | - |
| 0x117b70 new_iob | new_iob | 866a7291f99f48f3/0x70 | 0x226ca8 new_iob | - |
| 0x117be0 get_iob | get_iob | 4617ba815a46a0e5/0x24 | 0x226d18 get_iob | - |
| 0x117c08 _sceFsSemInit | __unwinding_cleanup | ab4ed038f9749a0c/0x8 | 0x1082c0 aiGetBestPointToBeDrivingNow__7Vehicle, 0x112cb0 CheckCollisions__7BurnMan, 0x11dcb8 CheckMinionCombo__5Combo, 0x120020 Death2Init__Fv, 0x12bf78 setupCheapDriving__12FodderDriver, 0x1523b8 saveAnimConfig__10Pedestrian, 0x1524d8 moveForward__10Pedestrianf, 0x159948 prisonShipInitBefore__Fv, 0x171990 updateHudSound__8HudSoundP7Vehicle, 0x171c90 playTankerHornSound__14FinalBossSoundP8_fvector, 0x176568 setACUnitDestroyed__16PrisonLevelSoundi, 0x17d0b0 updateWeaponSound__11WeaponSoundP7Vehicle, 0x18ffe0 uiFadeAmb__Fif, 0x1bdc18 animationSetChain__FR11_animHandleT0, 0x1c2c28 filePrintFileStatus__Fv, 0x1c3698 fileOutputTime__Fv, 0x1c3810 fogInitStats__Fv, 0x1d6a58 ieGsTweakInit__24IncognitoEntertainmentGSv, 0x1d6a60 tweakSetGsStuff__24IncognitoEntertainmentGSv, 0x1e74b8 particleUpdatePickupFX__FP3_csi, 0x1ebf80 plightUpdateLights__Fv, 0x1ec618 readBufDelete__FP7ReadBuf, 0x1ecd68 init__8resetcom, 0x1ecee0 getFileName__8resetcomPc, 0x1ef3b8 terrainTestCollision__Fv, 0x1f6530 terrainUpdateEarthQuake__Fi, 0x1f6538 terrainUpdateDeform__Fi, 0x1f7080 todInitStats__Fv, 0x1f87b8 DeleteEntry__12CTODLinkListi, 0x1f8808 SortList__12CTODLinkList, 0x1fbd18 preloadShellTextureFile__10BlitMasterPCc, 0x1fde98 viewTweakInit__Fv, 0x1fede0 voBufDelete__FP5VoBuf, 0x216900 __empty, 0x217108 __unwinding_cleanup, 0x21d178 __malloc_lock, 0x21d180 __malloc_unlock, 0x226d40 _sceFsSemInit, 0x226d48 _sceFsSemExit, 0x226d58 _sceFsSigSema, 0x226d60 _sceFsIntrSigSema | 0x102b88 fn_102b88, 0x103640 fn_103640, 0x104f48 fn_104f48, 0x1054c0 fn_1054c0, 0x105938 fn_105938, 0x106308 fn_106308, 0x106330 fn_106330, 0x106368 fn_106368, 0x109098 fn_109098, 0x109218 fn_109218, 0x109b70 fn_109b70, 0x113a98 fn_113a98, 0x1187d0 fn_1187d0, 0x11f630 fn_11f630, 0x11fb10 fn_11fb10, 0x1201c0 fn_1201c0, 0x120610 fn_120610, 0x121080 fn_121080, 0x123214 fn_123214, 0x124870 fn_124870, 0x12b4c4 fn_12b4c4, 0x12ba44 fn_12ba44, 0x12c71c fn_12c71c, 0x132f00 fn_132f00, 0x132f08 fn_132f08, 0x132fdc fn_132fdc, 0x1332c4 fn_1332c4, 0x138754 fn_138754, 0x138794 fn_138794, 0x13a794 fn_13a794, 0x149568 fn_149568 |
| 0x117c10 _sceFsSemExit | __unwinding_cleanup | ab4ed038f9749a0c/0x8 | 0x1082c0 aiGetBestPointToBeDrivingNow__7Vehicle, 0x112cb0 CheckCollisions__7BurnMan, 0x11dcb8 CheckMinionCombo__5Combo, 0x120020 Death2Init__Fv, 0x12bf78 setupCheapDriving__12FodderDriver, 0x1523b8 saveAnimConfig__10Pedestrian, 0x1524d8 moveForward__10Pedestrianf, 0x159948 prisonShipInitBefore__Fv, 0x171990 updateHudSound__8HudSoundP7Vehicle, 0x171c90 playTankerHornSound__14FinalBossSoundP8_fvector, 0x176568 setACUnitDestroyed__16PrisonLevelSoundi, 0x17d0b0 updateWeaponSound__11WeaponSoundP7Vehicle, 0x18ffe0 uiFadeAmb__Fif, 0x1bdc18 animationSetChain__FR11_animHandleT0, 0x1c2c28 filePrintFileStatus__Fv, 0x1c3698 fileOutputTime__Fv, 0x1c3810 fogInitStats__Fv, 0x1d6a58 ieGsTweakInit__24IncognitoEntertainmentGSv, 0x1d6a60 tweakSetGsStuff__24IncognitoEntertainmentGSv, 0x1e74b8 particleUpdatePickupFX__FP3_csi, 0x1ebf80 plightUpdateLights__Fv, 0x1ec618 readBufDelete__FP7ReadBuf, 0x1ecd68 init__8resetcom, 0x1ecee0 getFileName__8resetcomPc, 0x1ef3b8 terrainTestCollision__Fv, 0x1f6530 terrainUpdateEarthQuake__Fi, 0x1f6538 terrainUpdateDeform__Fi, 0x1f7080 todInitStats__Fv, 0x1f87b8 DeleteEntry__12CTODLinkListi, 0x1f8808 SortList__12CTODLinkList, 0x1fbd18 preloadShellTextureFile__10BlitMasterPCc, 0x1fde98 viewTweakInit__Fv, 0x1fede0 voBufDelete__FP5VoBuf, 0x216900 __empty, 0x217108 __unwinding_cleanup, 0x21d178 __malloc_lock, 0x21d180 __malloc_unlock, 0x226d40 _sceFsSemInit, 0x226d48 _sceFsSemExit, 0x226d58 _sceFsSigSema, 0x226d60 _sceFsIntrSigSema | 0x102b88 fn_102b88, 0x103640 fn_103640, 0x104f48 fn_104f48, 0x1054c0 fn_1054c0, 0x105938 fn_105938, 0x106308 fn_106308, 0x106330 fn_106330, 0x106368 fn_106368, 0x109098 fn_109098, 0x109218 fn_109218, 0x109b70 fn_109b70, 0x113a98 fn_113a98, 0x1187d0 fn_1187d0, 0x11f630 fn_11f630, 0x11fb10 fn_11fb10, 0x1201c0 fn_1201c0, 0x120610 fn_120610, 0x121080 fn_121080, 0x123214 fn_123214, 0x124870 fn_124870, 0x12b4c4 fn_12b4c4, 0x12ba44 fn_12ba44, 0x12c71c fn_12c71c, 0x132f00 fn_132f00, 0x132f08 fn_132f08, 0x132fdc fn_132fdc, 0x1332c4 fn_1332c4, 0x138754 fn_138754, 0x138794 fn_138794, 0x13a794 fn_13a794, 0x149568 fn_149568 |
| 0x117c18 _sceFsDbChk | sceMSIn_ATick | 7b0a8ca747ebb571/0x8 | 0x1040d8 aiGoingTooFast__7Vehicle, 0x1040e0 aiLockingOnHuntCs__7Vehicle, 0x114d30 GetClosestVehicleInFov__6Camerai, 0x160ea8 HasTimeElapsed__5Shell, 0x162d60 Use30HzMode__5Shell, 0x1d6068 hoserGotoBookmark__FP9HoserInfo, 0x1ecd60 oldStyleRead__8resetcomPc, 0x1f87c8 FindNodeByTime__12CTODLinkListf, 0x226d50 _sceFsDbChk | 0x123240 fn_123240, 0x124588 fn_124588, 0x132be0 fn_132be0, 0x132c7c fn_132c7c, 0x13ae2c fn_13ae2c, 0x13b354 fn_13b354, 0x140b48 fn_140b48, 0x1413b8 fn_1413b8, 0x141600 fn_141600, 0x141768 fn_141768, 0x141a20 fn_141a20, 0x1426b8 fn_1426b8, 0x142a48 fn_142a48 |
| 0x117c20 _sceFsSigSema | __unwinding_cleanup | ab4ed038f9749a0c/0x8 | 0x1082c0 aiGetBestPointToBeDrivingNow__7Vehicle, 0x112cb0 CheckCollisions__7BurnMan, 0x11dcb8 CheckMinionCombo__5Combo, 0x120020 Death2Init__Fv, 0x12bf78 setupCheapDriving__12FodderDriver, 0x1523b8 saveAnimConfig__10Pedestrian, 0x1524d8 moveForward__10Pedestrianf, 0x159948 prisonShipInitBefore__Fv, 0x171990 updateHudSound__8HudSoundP7Vehicle, 0x171c90 playTankerHornSound__14FinalBossSoundP8_fvector, 0x176568 setACUnitDestroyed__16PrisonLevelSoundi, 0x17d0b0 updateWeaponSound__11WeaponSoundP7Vehicle, 0x18ffe0 uiFadeAmb__Fif, 0x1bdc18 animationSetChain__FR11_animHandleT0, 0x1c2c28 filePrintFileStatus__Fv, 0x1c3698 fileOutputTime__Fv, 0x1c3810 fogInitStats__Fv, 0x1d6a58 ieGsTweakInit__24IncognitoEntertainmentGSv, 0x1d6a60 tweakSetGsStuff__24IncognitoEntertainmentGSv, 0x1e74b8 particleUpdatePickupFX__FP3_csi, 0x1ebf80 plightUpdateLights__Fv, 0x1ec618 readBufDelete__FP7ReadBuf, 0x1ecd68 init__8resetcom, 0x1ecee0 getFileName__8resetcomPc, 0x1ef3b8 terrainTestCollision__Fv, 0x1f6530 terrainUpdateEarthQuake__Fi, 0x1f6538 terrainUpdateDeform__Fi, 0x1f7080 todInitStats__Fv, 0x1f87b8 DeleteEntry__12CTODLinkListi, 0x1f8808 SortList__12CTODLinkList, 0x1fbd18 preloadShellTextureFile__10BlitMasterPCc, 0x1fde98 viewTweakInit__Fv, 0x1fede0 voBufDelete__FP5VoBuf, 0x216900 __empty, 0x217108 __unwinding_cleanup, 0x21d178 __malloc_lock, 0x21d180 __malloc_unlock, 0x226d40 _sceFsSemInit, 0x226d48 _sceFsSemExit, 0x226d58 _sceFsSigSema, 0x226d60 _sceFsIntrSigSema | 0x102b88 fn_102b88, 0x103640 fn_103640, 0x104f48 fn_104f48, 0x1054c0 fn_1054c0, 0x105938 fn_105938, 0x106308 fn_106308, 0x106330 fn_106330, 0x106368 fn_106368, 0x109098 fn_109098, 0x109218 fn_109218, 0x109b70 fn_109b70, 0x113a98 fn_113a98, 0x1187d0 fn_1187d0, 0x11f630 fn_11f630, 0x11fb10 fn_11fb10, 0x1201c0 fn_1201c0, 0x120610 fn_120610, 0x121080 fn_121080, 0x123214 fn_123214, 0x124870 fn_124870, 0x12b4c4 fn_12b4c4, 0x12ba44 fn_12ba44, 0x12c71c fn_12c71c, 0x132f00 fn_132f00, 0x132f08 fn_132f08, 0x132fdc fn_132fdc, 0x1332c4 fn_1332c4, 0x138754 fn_138754, 0x138794 fn_138794, 0x13a794 fn_13a794, 0x149568 fn_149568 |
| 0x117c28 _sceFsIntrSigSema | __unwinding_cleanup | ab4ed038f9749a0c/0x8 | 0x1082c0 aiGetBestPointToBeDrivingNow__7Vehicle, 0x112cb0 CheckCollisions__7BurnMan, 0x11dcb8 CheckMinionCombo__5Combo, 0x120020 Death2Init__Fv, 0x12bf78 setupCheapDriving__12FodderDriver, 0x1523b8 saveAnimConfig__10Pedestrian, 0x1524d8 moveForward__10Pedestrianf, 0x159948 prisonShipInitBefore__Fv, 0x171990 updateHudSound__8HudSoundP7Vehicle, 0x171c90 playTankerHornSound__14FinalBossSoundP8_fvector, 0x176568 setACUnitDestroyed__16PrisonLevelSoundi, 0x17d0b0 updateWeaponSound__11WeaponSoundP7Vehicle, 0x18ffe0 uiFadeAmb__Fif, 0x1bdc18 animationSetChain__FR11_animHandleT0, 0x1c2c28 filePrintFileStatus__Fv, 0x1c3698 fileOutputTime__Fv, 0x1c3810 fogInitStats__Fv, 0x1d6a58 ieGsTweakInit__24IncognitoEntertainmentGSv, 0x1d6a60 tweakSetGsStuff__24IncognitoEntertainmentGSv, 0x1e74b8 particleUpdatePickupFX__FP3_csi, 0x1ebf80 plightUpdateLights__Fv, 0x1ec618 readBufDelete__FP7ReadBuf, 0x1ecd68 init__8resetcom, 0x1ecee0 getFileName__8resetcomPc, 0x1ef3b8 terrainTestCollision__Fv, 0x1f6530 terrainUpdateEarthQuake__Fi, 0x1f6538 terrainUpdateDeform__Fi, 0x1f7080 todInitStats__Fv, 0x1f87b8 DeleteEntry__12CTODLinkListi, 0x1f8808 SortList__12CTODLinkList, 0x1fbd18 preloadShellTextureFile__10BlitMasterPCc, 0x1fde98 viewTweakInit__Fv, 0x1fede0 voBufDelete__FP5VoBuf, 0x216900 __empty, 0x217108 __unwinding_cleanup, 0x21d178 __malloc_lock, 0x21d180 __malloc_unlock, 0x226d40 _sceFsSemInit, 0x226d48 _sceFsSemExit, 0x226d58 _sceFsSigSema, 0x226d60 _sceFsIntrSigSema | 0x102b88 fn_102b88, 0x103640 fn_103640, 0x104f48 fn_104f48, 0x1054c0 fn_1054c0, 0x105938 fn_105938, 0x106308 fn_106308, 0x106330 fn_106330, 0x106368 fn_106368, 0x109098 fn_109098, 0x109218 fn_109218, 0x109b70 fn_109b70, 0x113a98 fn_113a98, 0x1187d0 fn_1187d0, 0x11f630 fn_11f630, 0x11fb10 fn_11fb10, 0x1201c0 fn_1201c0, 0x120610 fn_120610, 0x121080 fn_121080, 0x123214 fn_123214, 0x124870 fn_124870, 0x12b4c4 fn_12b4c4, 0x12ba44 fn_12ba44, 0x12c71c fn_12c71c, 0x132f00 fn_132f00, 0x132f08 fn_132f08, 0x132fdc fn_132fdc, 0x1332c4 fn_1332c4, 0x138754 fn_138754, 0x138794 fn_138794, 0x13a794 fn_13a794, 0x149568 fn_149568 |
| 0x117d78 _fs_version | _fs_version | ca9afa8fe7ed510c/0x64 | 0x226eb0 _fs_version, 0x227d20 _lf_version | - |
| 0x118220 fs_read_intr | fs_read_intr | 577804c4b22ca315/0x98 | 0x227358 fs_read_intr | - |
| 0x1189f8 sceSifLoadIopHeap | sceSifLoadIopHeap | ff4e293a278f323a/0xf0 | 0x227b30 sceSifLoadIopHeap | 0x13f6a0 sceSifLoadIopHeap |
| 0x118ae8 _lf_bind | _lf_bind | c4bf29f8fe838c76/0x100 | 0x227c20 _lf_bind | 0x13f9e0 fn_13f9e0 |
| 0x118be8 _lf_version | _fs_version | ca9afa8fe7ed510c/0x64 | 0x226eb0 _fs_version, 0x227d20 _lf_version | - |
| 0x118e78 _sceSifLoadModule | _sceSifLoadModule | 61534954ba7a78e2/0x200 | 0x227fb0 _sceSifLoadModule | - |
| 0x119098 _sceSifLoadElfPart | _sceSifLoadElfPart | e10ad50bac857790/0x104 | 0x2281d0 _sceSifLoadElfPart | 0x140420 _sceSifLoadElfPart |
| 0x1191a0 sceSifLoadElfPart | sceSifLoadElfPart | 098406f4d061bbe3/0x1c | 0x2282d8 sceSifLoadElfPart | 0x140528 fn_140528 |
| 0x1191c0 sceSifLoadElf | sceSifLoadElf | 076603e68446d272/0x28 | 0x2282f8 sceSifLoadElf | - |
| 0x1191e8 sceSifGetIopAddr | sceSifGetIopAddr | 543a94df7e345d4a/0xec | 0x228320 sceSifGetIopAddr | 0x140570 sceSifGetIopAddr |
| 0x1192d8 sceSifSetIopAddr | sceSifSetIopAddr | 643b08b462ebdcf7/0xdc | 0x228410 sceSifSetIopAddr | 0x140660 sceSifSetIopAddr |
| 0x11e0d8 _lmcGetClientPtr | _lmcGetClientPtr | 6b3b8d554ae26cd5/0x24 | 0x206850 _lmcGetClientPtr | - |
| 0x11e458 mceIntrReadFixAlign | mceIntrReadFixAlign | 35d72f37600cb372/0x90 | 0x206bd0 mceIntrReadFixAlign | - |
| 0x11e7e8 mceGetInfoApdx | mceGetInfoApdx | 6288b063eae8bbc0/0x54 | 0x206f60 mceGetInfoApdx | - |
| 0x11ea60 mceStorePwd | mceStorePwd | 565bc3c84464bb0e/0x84 | 0x2071d8 mceStorePwd | - |
| 0x11f168 sceMSIn_Init | sceMSIn_Init | a66e614b5c56dac3/0x80 | - | - |
| 0x11f1e8 sceMSIn_ATick | sceMSIn_ATick | 7b0a8ca747ebb571/0x8 | 0x1040d8 aiGoingTooFast__7Vehicle, 0x1040e0 aiLockingOnHuntCs__7Vehicle, 0x114d30 GetClosestVehicleInFov__6Camerai, 0x160ea8 HasTimeElapsed__5Shell, 0x162d60 Use30HzMode__5Shell, 0x1d6068 hoserGotoBookmark__FP9HoserInfo, 0x1ecd60 oldStyleRead__8resetcomPc, 0x1f87c8 FindNodeByTime__12CTODLinkListf, 0x226d50 _sceFsDbChk | 0x123240 fn_123240, 0x124588 fn_124588, 0x132be0 fn_132be0, 0x132c7c fn_132c7c, 0x13ae2c fn_13ae2c, 0x13b354 fn_13b354, 0x140b48 fn_140b48, 0x1413b8 fn_1413b8, 0x141600 fn_141600, 0x141768 fn_141768, 0x141a20 fn_141a20, 0x1426b8 fn_1426b8, 0x142a48 fn_142a48 |
| 0x11f1f0 sceMSIn_Load | sceMSIn_ATick | 7b0a8ca747ebb571/0x8 | 0x1040d8 aiGoingTooFast__7Vehicle, 0x1040e0 aiLockingOnHuntCs__7Vehicle, 0x114d30 GetClosestVehicleInFov__6Camerai, 0x160ea8 HasTimeElapsed__5Shell, 0x162d60 Use30HzMode__5Shell, 0x1d6068 hoserGotoBookmark__FP9HoserInfo, 0x1ecd60 oldStyleRead__8resetcomPc, 0x1f87c8 FindNodeByTime__12CTODLinkListf, 0x226d50 _sceFsDbChk | 0x123240 fn_123240, 0x124588 fn_124588, 0x132be0 fn_132be0, 0x132c7c fn_132c7c, 0x13ae2c fn_13ae2c, 0x13b354 fn_13b354, 0x140b48 fn_140b48, 0x1413b8 fn_1413b8, 0x141600 fn_141600, 0x141768 fn_141768, 0x141a20 fn_141a20, 0x1426b8 fn_1426b8, 0x142a48 fn_142a48 |
| 0x11f1f8 put_message | put_message | 3d56f0c7ba65c2cb/0x94 | - | - |
| 0x11f290 sceMSIn_PutMsg | sceMSIn_PutMsg | 851e80980ddb01a2/0xb0 | - | - |
| 0x11f340 sceMSIn_PutExcMsg | sceMSIn_PutExcMsg | b3c94bf3e1bc8279/0x78 | - | - |
| 0x11f3b8 sceMSIn_PutHsMsg | sceMSIn_PutHsMsg | 50b0853f32ab72c0/0x48 | - | - |
| 0x11f400 _send_to_iop | _send_to_iop | a59b881193361ac6/0x130 | - | - |
| 0x120268 scePadGetButtonMask | scePadGetButtonMask | 67290bcdb47c7c07/0xb4 | 0x205d40 scePadGetButtonMask | - |
| 0x120750 sceGifPkInit | sceGifPkInit | 662614cf28c2765c/0x10 | - | - |
| 0x120760 sceGifPkReset | sceGifPkReset | 37d0e914e898e240/0x10 | - | - |
| 0x120770 sceGifPkTerminate | sceGifPkTerminate | 4f671753f6c9238f/0x58 | - | - |
| 0x1207c8 sceGifPkCnt | sceGifPkCnt | ea08997bb184f53f/0x74 | - | - |
| 0x120840 sceGifPkRef | sceVif1PkRef | ae301b9c2111e5e6/0x98 | - | - |
| 0x1208d8 sceGifPkEnd | sceGifPkCnt | ea08997bb184f53f/0x74 | - | - |
| 0x120950 sceGifPkReserve | sceGifPkReserve | ce2030d11bd54332/0x14 | - | - |
| 0x120968 sceGifPkOpenGifTag | sceGifPkOpenGifTag | d473c6bf060a457d/0x18 | - | - |
| 0x120980 sceGifPkCloseGifTag | sceGifPkCloseGifTag | 470bf054f2e04228/0x9c | - | - |
| 0x120a20 sceGifPkAddGsAD | sceGifPkAddGsAD | ef9ef3f5f5b98155/0x24 | - | - |
| 0x120a48 sceGifPkRefLoadImage | sceGifPkRefLoadImage | da4a325ea43c3283/0x1c0 | - | - |
| 0x120c08 sceVif1PkInit | sceGifPkInit | 662614cf28c2765c/0x10 | - | - |
| 0x120c18 sceVif1PkReset | sceGifPkReset | 37d0e914e898e240/0x10 | - | - |
| 0x120c28 sceVif1PkTerminate | sceGifPkTerminate | 4f671753f6c9238f/0x58 | - | - |
| 0x120c80 sceVif1PkCnt | sceVif1PkCnt | 81774121401ce6f4/0x58 | - | - |
| 0x120cd8 sceVif1PkRef | sceVif1PkRef | ae301b9c2111e5e6/0x98 | - | - |
| 0x120d70 sceVif1PkCall | sceVif1PkCall | 62732bf59855c601/0x70 | - | - |
| 0x120de0 sceVif1PkEnd | sceVif1PkCnt | 81774121401ce6f4/0x58 | - | - |
| 0x120e38 sceVif1PkOpenDirectCode | sceVif1PkOpenDirectCode | 4f301b059b41cde9/0x58 | - | - |
| 0x120e90 sceVif1PkCloseDirectCode | sceVif1PkCloseDirectCode | 3e6f38ffdaedb0e0/0x2c | - | - |
| 0x120ec0 sceVif1PkOpenGifTag | sceVif1PkOpenGifTag | 5b81171b2a397cf5/0x18 | - | - |
| 0x120ed8 sceVif1PkCloseGifTag | sceVif1PkCloseGifTag | 7e63ad5d811f1cb8/0x9c | - | - |
| 0x120f78 sceVif1PkReserve | sceGifPkReserve | ce2030d11bd54332/0x14 | - | - |
| 0x120f90 sceVif1PkAlign | sceVif1PkAlign | e88104d6b349dc20/0x7c | - | - |
| 0x121010 sceVif1PkAddCode | sceVif1PkAddCode | 139a3fcb0ffb342b/0x14 | - | - |
| 0x121028 sceVif1PkAddGsAD | sceVif1PkAddGsAD | f6c6d488c1f3fd63/0x30 | - | - |
| 0x121058 sceVif1PkRefLoadImage | sceVif1PkRefLoadImage | 8bd4cca89a56772e/0x1e8 | - | - |
| 0x121240 sceSdRemoteInit | sceSdRemoteInit | 059a34b0709baf59/0xbc | - | - |
| 0x121300 sceSdTransToIOP | sceSdTransToIOP | 3383e4edf3cfc6a0/0x70 | - | - |
| 0x121370 sceSdCallBack | sceSdCallBack | f3e4ea78d9444a3a/0xc | - | - |
| 0x121380 sceSdRemote | sceSdRemote | b8967c408ab76a61/0x204 | - | - |
| 0x1215b8 sceVu0MulMatrix | sceVu0MulMatrix | 4ac21d0845958979/0x44 | - | - |
| 0x121738 sceVu0DivVector | sceVu0DivVector | a9d232a9a00a9ae0/0x20 | - | - |
| 0x121758 sceVu0DivVectorXYZ | sceVu0DivVectorXYZ | 173f7f8465ee5280/0x20 | - | - |
| 0x121778 sceVu0InterVector | sceVu0InterVector | 2d6d321c7808e697/0x28 | - | - |
| 0x1217d0 sceVu0MulVector | sceVu0MulVector | ec90576f79f3a8c6/0x14 | - | - |
| 0x121868 sceVu0FTOI4Vector | sceVu0FTOI4Vector | 3dcec9697ce33d17/0x10 | - | - |
| 0x121878 sceVu0FTOI0Vector | sceVu0FTOI0Vector | d94b280c53b36922/0x10 | - | - |
| 0x121888 sceVu0ITOF4Vector | sceVu0ITOF4Vector | 055cf979cd2e1bd7/0x10 | - | - |
| 0x121898 sceVu0ITOF0Vector | sceVu0ITOF0Vector | 7535721a6a61bce2/0x10 | - | - |
| 0x1218d0 _sceVu0ecossin | _sceVu0ecossin | 7f2d887c28f2626f/0x74 | - | - |
| 0x121948 sceVu0RotMatrixZ | sceVu0RotMatrixZ | 65c380dbb13bb4ce/0xa4 | - | - |
| 0x1219f0 sceVu0RotMatrixX | sceVu0RotMatrixX | 0d5fd2560eebea0b/0xa8 | - | - |
| 0x121b40 sceVu0RotMatrix | sceVu0RotMatrix | c5d4af6b7061f08c/0x50 | - | - |
| 0x121b90 sceVu0ClampVector | sceVu0ClampVector | 859a24a30a650b71/0x24 | - | - |
| 0x121c68 sceVu0NormalLightMatrix | sceVu0NormalLightMatrix | c7041bd9c4a845b1/0xc0 | - | - |
| 0x121d28 sceVu0LightColorMatrix | sceVu0LightColorMatrix | 371dbaf2bf48fc7a/0x68 | - | - |
| 0x121d90 sceVu0ViewScreenMatrix | sceVu0ViewScreenMatrix | 73f747decdfe01cd/0x104 | - | - |
| 0x121e98 sceVu0DropShadowMatrix | sceVu0DropShadowMatrix | 632c07fc22de02c0/0x190 | - | - |
| 0x122028 sceVu0RotTransPersN | sceVu0RotTransPersN | cec503b110318032/0x58 | - | - |
| 0x122080 sceVu0RotTransPers | sceVu0RotTransPers | 5e3757e162d810ed/0x44 | - | - |
| 0x122130 sceVu0ClipScreen | sceVu0ClipScreen | 50878e7586c2a314/0x48 | - | - |
| 0x122178 sceVu0ClipScreen3 | sceVu0ClipScreen3 | 7ab14835adb0eb1c/0x60 | - | - |
| 0x1221d8 sceVu0ClipAll | sceVu0ClipAll | 99a1f7664a8f7008/0x8c | - | - |
| 0x122268 sceVpu0Reset | sceVpu0Reset | 228a6d8fc7e73f0b/0x5c | - | - |

## CodeWarrior C++ runtime: `cxxrt_cw.cpp`

| DC | routine | signature | TMB | VP2S |
|---|---|---|---|---|
| 0x1222d0 __construct_array | __construct_array | d2f0f711c810aed2/0x12c | - | - |
| 0x122400 __construct_new_array | __construct_new_array | ce1423316969950b/0x14c | - | - |
| 0x122550 __dl__FPv | __dl__FPv | 682b240ebf6b5404/0x40 | - | - |
| 0x122590 __dt__Q23std9exceptionFv | __dt__Q23std9exceptionFv | 5fa66a76b4f67ed4/0x6c | - | - |
| 0x122600 what__Q23std9exceptionCFv | _localeconv_r | 69cfc1b3f9063fcc/0xc | 0x1d5068 hierGetBigBufAddr__Fv, 0x1d6198 hoserGetHoserInfo__Fv, 0x1eb318 plightGetParaLight__Fv, 0x1ec2b8 plightGetPktPtr__Fv, 0x1fc520 getLoadbarPacket__Fv, 0x201d60 ctxGetDefaultGSCtx__Fv, 0x2034c0 sceGsGetGParam, 0x21abc8 what__C9bad_alloc, 0x221b58 _localeconv_r, 0x225688 sceSifGetDataTable | 0x10d0f0 fn_10d0f0, 0x121cc0 fn_121cc0, 0x131eb0 fn_131eb0 |
| 0x122610 __throw_catch_compare | __throw_catch_compare | 1264f5be1659faed/0x26c | - | - |
| 0x122880 unexpected__3stdFv | unexpected__3stdFv | 422c9db5c443e273/0x24 | - | - |
| 0x1228b0 terminate__3stdFv | unexpected__3stdFv | 422c9db5c443e273/0x24 | - | - |
| 0x1228e0 duhandler__3stdFv | unexpected__3stdFv | 422c9db5c443e273/0x24 | - | - |
| 0x122910 dthandler__3stdFv | dthandler__3stdFv | 1fd2bffee9f04a21/0x1c | - | - |
| 0x122930 __register_global_object | __register_global_object | cfeb3d6efd3f2ae5/0x24 | - | - |
| 0x122960 __initialize_cpp_rts | __initialize_cpp_rts | b394cbf22e4f9a15/0x54 | - | - |
| 0x1229c0 __DecodeUnsignedNumber__FPcPUi | __DecodeUnsignedNumber__FPcPUi | 4bb290a755ab59a8/0xa0 | - | - |
| 0x122a60 __DecodeSignedNumber__FPcPi | __DecodeSignedNumber__FPcPi | 08cfaf4c62710f64/0xa0 | - | - |
| 0x122b00 __end__catch | __end__catch | de7ae8282971b347/0x38 | - | - |
| 0x122b40 __unexpected | __unexpected | a977ca6d78d03891/0x1c0 | - | - |
| 0x122d00 __dt__Q23std13bad_exceptionFv | __dt__Q23std13bad_exceptionFv | 523e4067d663c14c/0x84 | - | - |
| 0x122d90 what__Q23std13bad_exceptionCFv | _localeconv_r | 69cfc1b3f9063fcc/0xc | 0x1d5068 hierGetBigBufAddr__Fv, 0x1d6198 hoserGetHoserInfo__Fv, 0x1eb318 plightGetParaLight__Fv, 0x1ec2b8 plightGetPktPtr__Fv, 0x1fc520 getLoadbarPacket__Fv, 0x201d60 ctxGetDefaultGSCtx__Fv, 0x2034c0 sceGsGetGParam, 0x21abc8 what__C9bad_alloc, 0x221b58 _localeconv_r, 0x225688 sceSifGetDataTable | 0x10d0f0 fn_10d0f0, 0x121cc0 fn_121cc0, 0x131eb0 fn_131eb0 |

## libvu0 and DC's vector helpers: `libvu0.cpp`

| DC | routine | signature | TMB | VP2S |
|---|---|---|---|---|
| 0x121588 sceVu0ApplyMatrix | sceVu0ApplyMatrix | 607f6053890641e8/0x2c | - | - |
| 0x121600 sceVu0OuterProduct | sceVu0OuterProduct | 999d3a0b64156d30/0x1c | - | - |
| 0x121620 sceVu0InnerProduct | sceVu0InnerProduct | 6f0b90e12d749617/0x24 | - | - |
| 0x121648 sceVu0Normalize | sceVu0Normalize | cd6f48329c4afb76/0x34 | - | - |
| 0x121680 sceVu0TransposeMatrix | sceVu0TransposeMatrix | 1ada0827553fabdc/0x44 | - | - |
| 0x1216c8 sceVu0InversMatrix | sceVu0InversMatrix | d5df57267c7801b7/0x6c | - | - |
| 0x1217a0 sceVu0AddVector | sceVu0AddVector | bfbcbb53a5ebb448/0x14 | - | - |
| 0x1217b8 sceVu0SubVector | sceVu0SubVector | 39bf9717f826248c/0x14 | - | - |
| 0x1217e8 sceVu0ScaleVector | sceVu0ScaleVector | 73e98887cfe06199/0x18 | - | - |
| 0x121800 sceVu0TransMatrix | sceVu0TransMatrix | 6089d9d6ef124bce/0x2c | - | - |
| 0x121830 sceVu0CopyVector | sceVu0CopyVector | fe11c5387e624908/0xc | - | - |
| 0x121840 sceVu0CopyMatrix | sceVu0CopyMatrix | 85da155ec9e18c40/0x24 | - | - |
| 0x1218a8 sceVu0UnitMatrix | sceVu0UnitMatrix | 29a8546a05a03e5e/0x28 | - | - |
| 0x121a98 sceVu0RotMatrixY | sceVu0RotMatrixY | 73cbf003b30bf268/0xa8 | - | - |
| 0x121bb8 sceVu0CameraMatrix | sceVu0CameraMatrix | 3866ee510911cc73/0xb0 | - | - |
| 0x1220c8 sceVu0CopyVectorXYZ | sceVu0CopyVectorXYZ | 6ba7363327ae79b8/0x1c | 0x1daf88 mathfCopyVector__FP8_fvectorT0 | - |
| 0x1220e8 sceVu0InterVectorXYZ | sceVu0InterVectorXYZ | ae206109fbf18c5d/0x2c | - | - |
| 0x122118 sceVu0ScaleVectorXYZ | sceVu0ScaleVectorXYZ | 5139604bd5d0edfb/0x18 | - | - |
| 0x122da0 mwInit | mwInit | 47ae56b6856111fd/0x40 | - | - |
| 0x122de0 mwOverlayInit | mwOverlayInit | 64091ac7fd66e2b9/0x8c | - | - |
| 0x122e70 MWNotifyOverlayLoaded | __unwinding_cleanup | ab4ed038f9749a0c/0x8 | 0x1082c0 aiGetBestPointToBeDrivingNow__7Vehicle, 0x112cb0 CheckCollisions__7BurnMan, 0x11dcb8 CheckMinionCombo__5Combo, 0x120020 Death2Init__Fv, 0x12bf78 setupCheapDriving__12FodderDriver, 0x1523b8 saveAnimConfig__10Pedestrian, 0x1524d8 moveForward__10Pedestrianf, 0x159948 prisonShipInitBefore__Fv, 0x171990 updateHudSound__8HudSoundP7Vehicle, 0x171c90 playTankerHornSound__14FinalBossSoundP8_fvector, 0x176568 setACUnitDestroyed__16PrisonLevelSoundi, 0x17d0b0 updateWeaponSound__11WeaponSoundP7Vehicle, 0x18ffe0 uiFadeAmb__Fif, 0x1bdc18 animationSetChain__FR11_animHandleT0, 0x1c2c28 filePrintFileStatus__Fv, 0x1c3698 fileOutputTime__Fv, 0x1c3810 fogInitStats__Fv, 0x1d6a58 ieGsTweakInit__24IncognitoEntertainmentGSv, 0x1d6a60 tweakSetGsStuff__24IncognitoEntertainmentGSv, 0x1e74b8 particleUpdatePickupFX__FP3_csi, 0x1ebf80 plightUpdateLights__Fv, 0x1ec618 readBufDelete__FP7ReadBuf, 0x1ecd68 init__8resetcom, 0x1ecee0 getFileName__8resetcomPc, 0x1ef3b8 terrainTestCollision__Fv, 0x1f6530 terrainUpdateEarthQuake__Fi, 0x1f6538 terrainUpdateDeform__Fi, 0x1f7080 todInitStats__Fv, 0x1f87b8 DeleteEntry__12CTODLinkListi, 0x1f8808 SortList__12CTODLinkList, 0x1fbd18 preloadShellTextureFile__10BlitMasterPCc, 0x1fde98 viewTweakInit__Fv, 0x1fede0 voBufDelete__FP5VoBuf, 0x216900 __empty, 0x217108 __unwinding_cleanup, 0x21d178 __malloc_lock, 0x21d180 __malloc_unlock, 0x226d40 _sceFsSemInit, 0x226d48 _sceFsSemExit, 0x226d58 _sceFsSigSema, 0x226d60 _sceFsIntrSigSema | 0x102b88 fn_102b88, 0x103640 fn_103640, 0x104f48 fn_104f48, 0x1054c0 fn_1054c0, 0x105938 fn_105938, 0x106308 fn_106308, 0x106330 fn_106330, 0x106368 fn_106368, 0x109098 fn_109098, 0x109218 fn_109218, 0x109b70 fn_109b70, 0x113a98 fn_113a98, 0x1187d0 fn_1187d0, 0x11f630 fn_11f630, 0x11fb10 fn_11fb10, 0x1201c0 fn_1201c0, 0x120610 fn_120610, 0x121080 fn_121080, 0x123214 fn_123214, 0x124870 fn_124870, 0x12b4c4 fn_12b4c4, 0x12ba44 fn_12ba44, 0x12c71c fn_12c71c, 0x132f00 fn_132f00, 0x132f08 fn_132f08, 0x132fdc fn_132fdc, 0x1332c4 fn_1332c4, 0x138754 fn_138754, 0x138794 fn_138794, 0x13a794 fn_13a794, 0x149568 fn_149568 |
| 0x122e80 mwBload | mwBload | 2b317dbef9bed588/0xb4 | - | - |
| 0x122f40 mwLoadOverlay | mwLoadOverlay | cf412e40e0088f98/0x70 | - | - |
| 0x122fb0 VectorMax__FPfPfPf | VectorMax__FPfPfPf | d1d440d6dec829f3/0x18 | - | - |
| 0x122fd0 VectorMax__FPfPfPfPf | VectorMax__FPfPfPfPf | 57f2cde72e0ded44/0x20 | - | - |
| 0x122ff0 VectorMax__FPfPfPfPfPf | VectorMax__FPfPfPfPfPf | b427c3a8a94353c1/0x28 | - | - |
| 0x123020 VectorMin__FPfPfPf | VectorMin__FPfPfPf | feb48848464cd1af/0x18 | - | - |
| 0x123040 VectorMin__FPfPfPfPfPf | VectorMin__FPfPfPfPfPf | 917d0156f01e9a05/0x28 | - | - |
| 0x123070 VectorMaxMin__FPfPfPfPf | VectorMaxMin__FPfPfPfPf | 2f095497b0b31956/0x20 | - | - |
| 0x123090 VectorMaxMin__FPfPfPfPfPf | VectorMaxMin__FPfPfPfPfPf | 1ff5ea476e18903b/0x2c | - | - |
| 0x1230c0 VectorMaxMin__FPfPfPfPfPfPf | VectorMaxMin__FPfPfPfPfPfPf | 262d6ee936a6ff01/0x38 | - | - |
| 0x123100 PlaneNormal__FPfPfPfPf | PlaneNormal__FPfPfPfPf | 05fdee57c8e97658/0x28 | - | - |
| 0x123130 DistPlanePoint__FPfPfPf | DistPlanePoint__FPfPfPf | a3c5b376e3632878/0x4c | - | - |
| 0x123560 DistVector__FPf | DistVector__FPf | 6dc7ac0c05e30956/0x30 | - | - |
| 0x123590 DistVector__FPfPf | DistVector__FPfPf | 120eca284e2ce383/0x38 | - | - |
| 0x1235d0 MulMatrix__FPA4_fPA4_fPA4_f | MulMatrix__FPA4_fPA4_fPA4_f | 33a54af0bb5eb314/0x78 | - | - |
| 0x1237e0 ApplyMatrixN__FPA4_fPA4_fPA4_fi | ApplyMatrixN__FPA4_fPA4_fPA4_fi | 26c50e913779d4cc/0x60 | - | - |
| 0x123840 VectorInterpolate__FPfPfPffi | VectorInterpolate__FPfPfPffi | 6ae76ed867c43e6d/0x18c | - | - |
| 0x1239d0 AngleInterpolate__Ffffi | AngleInterpolate__Ffffi | b5cc13068c89859d/0x160 | - | - |
| 0x12a300 pre_trance_normal__FPA4_f | pre_trance_normal__FPA4_f | ad24bf61e2031d3c/0x18 | - | - |
| 0x12a320 trance_normal__FPfPfPfPf | trance_normal__FPfPfPfPf | a2494d22a82b133e/0x68 | - | - |
| 0x12a390 PickUpNearPoly__6CFrameFP6CCPolyRC7CBoxVu0 | (not shared) | 72b5b4a803ceef2b/0x274 | - | - |
| 0x13b390 StopCloth__10CCharacterFi | StopCloth__10CCharacterFi | 41a06b2f47a299fa/0x44 | - | - |
| 0x13b3e0 StretchBind2__FPfPfPf | StretchBind2__FPfPfPf | d801845e516a190c/0x64 | - | - |
| 0x13b450 vuabs__FPf | DistVector__FPf | 6dc7ac0c05e30956/0x30 | - | - |
| 0x13b480 SetDir__5CWindFPf | SetDir__5CWindFPf | 86782016936cc089/0x24 | - | - |

## Step 3: TMB's library routines

Step 3 of `docs/specs/shared-decomp.md`: the library functions TMB still lifted after step 2 (its `decomp/src/lifted/`, less the game's own files), written as shared routines from TMB's generated code (each statement in the lifter's form, every masked field through its reference: `tools/decomp_sig.py`'s scan says which instruction holds which reference). Each binds in TMB's ELF (SCUS_971.01) at the function it was written from, by its symbol's extent; the differential against TMB's lifted original agrees on random states with forced stops and resumes. Matches in VP2S (SLUS_214.52, stripped: `recomp/maps/main.map`'s extents; no gp, so no routine with a gp reference binds there) and DC (SCUS_971.11, its function symbols and start-up code) as in step 2.

| file | functions | routines | with a match in VP2S | in DC |
|---|---|---|---|---|
| `sdk_libmpeg.cpp` | 82 | 82 | 0 | 0 |
| `sdk_libipu.cpp` | 3 | 3 | 0 | 0 |
| `sdk_liblgdev.cpp` | 19 | 19 | 0 | 0 |
| `sdk_libcdvd.cpp` | 4 | 4 | 0 | 0 |
| `sdk_libpad.cpp` | 1 | 1 | 0 | 0 |
| `sdk_libkernel.cpp` | 5 | 5 | 2 | 0 |
| `cxxrt_gcc.cpp` | 48 | 30 | 0 | 0 |
| `stl_gcc.cpp` | 27 | 19 | 1 | 0 |
| `libgcc2.cpp` | 6 | 6 | 2 | 0 |
| `newlib.cpp` | 4 | 4 | 2 | 0 |
| **all** | **199** | **173** | **7** | **0** |

TMB's 199 functions have 173 distinct signatures (one routine binds every function with its signature: the type_info functions `__tf*`, the destructors `_$_*`, the two instantiations of the STL map's code). None matches DC (CodeWarrior and SDK 2.1.x: other code); VP2S (GCC 2.9x like TMB, a later SDK) shares sbrk, topThread, exit, __floatdisf, powf, rint and an 8-byte tail-call stub.

### Sony's libmpeg (mpeg.c, mpc.c, csc.c): `sdk_libmpeg.cpp`

| TMB | routine | signature | VP2S | DC |
|---|---|---|---|---|
| 0x208a28 sceMpegGetPictureRAW8 | sceMpegGetPictureRAW8 | a9b0d42e8b4ba226/0x44 | - | - |
| 0x208a70 sceMpegGetPictureRAW8xy | sceMpegGetPictureRAW8xy | a20e4b316714f8b3/0x50 | - | - |
| 0x208ad8 sceMpegGetDecodeMode | sceMpegGetDecodeMode | cb6f6c0b1b2cce9f/0x20 | - | - |
| 0x208b08 sceMpegIsRefBuffEmpty | sceMpegIsRefBuffEmpty | 645b763b6a01eeee/0x10 | - | - |
| 0x208b58 sceMpegClearRefBuff | sceMpegClearRefBuff | e88a62cd321849ab/0x68 | - | - |
| 0x208be8 _dispatchMpegCallback | _dispatchMpegCallback | b62c07dfe8173e6b/0x50 | - | - |
| 0x208c38 _dispatchMpegCbNodata | _dispatchMpegCbNodata | 982e9db734158ac1/0x24 | - | - |
| 0x208c60 sceMpegSetDefaultPtsGap | sceMpegSetDefaultPtsGap | e909a14e5f846526/0x14 | - | - |
| 0x208c78 sceMpegResetDefaultPtsGap | sceMpegResetDefaultPtsGap | ce5c7d48c95ee026/0x10 | - | - |
| 0x208cf0 sceSetPtm | sceSetPtm | cda2340153dd5453/0x14 | - | - |
| 0x208d40 _alalcAlloc | _alalcAlloc | 10219b2c73b0bed4/0x68 | - | - |
| 0x208dc0 _getpic | _getpic | 0346d11eab12d357/0x170 | - | - |
| 0x208f30 _decodeOrSkipFrame | _decodeOrSkipFrame | 1178d39a7241ac2d/0x124 | - | - |
| 0x209058 _decodeOrSkip | _decodeOrSkip | 5fe5a5d349e678f4/0x3c | - | - |
| 0x209098 _decodeOrSkipField | _decodeOrSkipField | 62096978545006eb/0x170 | - | - |
| 0x209208 _sceMpegFlush | _sceMpegFlush | 8cc0e4d5e0b5ebee/0x70 | - | - |
| 0x209e70 _motionComp0 | _motionComp0 | cf7522ec64e34457/0x334 | - | - |
| 0x20a1a8 _getAllRefs | _getAllRefs | 4f09529c6493dcbe/0x6b0 | - | - |
| 0x20a858 _getRef0 | _getRef0 | 3c5e65637866e965/0x420 | - | - |
| 0x20ac78 _doMC | _doMC | 02a943115fc2a6f3/0x18c | - | - |
| 0x20ae08 _rix_000 | _rix_000 | 302963da03ca9a68/0x74 | - | - |
| 0x20ae80 _ri0_000 | _ri0_000 | a6daab69490cb090/0x94 | - | - |
| 0x20af18 _rix_001 | _rix_001 | fc1ca6508be1dc6b/0xb4 | - | - |
| 0x20afd0 _ri0_001 | _ri0_001 | 5979d0a563d6c5ae/0xcc | - | - |
| 0x20b0a0 _rix_010 | _rix_010 | 7a81763e489cfd40/0xac | - | - |
| 0x20b150 _ri0_010 | _ri0_010 | a1618257ae93b639/0xb8 | - | - |
| 0x20b208 _rix_011 | _rix_011 | 00a3d3ef713158f0/0xf8 | - | - |
| 0x20b300 _ri0_011 | _ri0_011 | 7b02717a47fede42/0xfc | - | - |
| 0x20b400 _rix_100 | _rix_100 | d0f0f1293c656bf9/0xa4 | - | - |
| 0x20b4a8 _ri0_100 | _ri0_100 | b575d7bb58a7c65e/0xac | - | - |
| 0x20b558 _rix_101 | _rix_101 | 32874d3925e070cb/0xe4 | - | - |
| 0x20b640 _ri0_101 | _ri0_101 | bbf86a2514537d26/0xe4 | - | - |
| 0x20b728 _rix_110 | _rix_110 | 4ccc8723761ee2d8/0xdc | - | - |
| 0x20b808 _ri0_110 | _ri0_110 | 869c25da23be91ff/0xd0 | - | - |
| 0x20b8d8 _rix_111 | _rix_111 | f33260073d05b9d7/0x128 | - | - |
| 0x20ba00 _ri0_111 | _ri0_111 | 6cdabdeed77cf829/0x114 | - | - |
| 0x20bb18 _copyAddRefImage | _copyAddRefImage | 714ad3620d77a378/0x5c | - | - |
| 0x20bb78 _copyRefImage | _copyRefImage | ab85a43fc06e417b/0x60 | - | - |
| 0x20bbd8 _ipuSetMPEG1 | _ipuSetMPEG1 | eabe46630451ea65/0x28 | - | - |
| 0x20bc00 _waitBdecOut | _waitBdecOut | 5877adddbb9772a5/0x1fc | - | - |
| 0x20be00 _dmVector | _dmVector | 615ff833b0a7a442/0x1c | - | - |
| 0x20be20 _dualPrimeVector | _dualPrimeVector | ef227e1c327a4fea/0x188 | - | - |
| 0x20bfa8 _mbAddressIncrement | _mbAddressIncrement | 18753dda64ddfc3e/0x110 | - | - |
| 0x20c0b8 _pictureData0 | _pictureData0 | 7c9afe2d76aef2f6/0x124 | - | - |
| 0x20c1e0 _sliceA0 | _sliceA0 | 4825fe4a32ab5553/0x124 | - | - |
| 0x20c308 _slice0 | _slice0 | 211ef6f389c45739/0x200 | - | - |
| 0x20c508 _skipMB0 | _skipMB0 | 1168a12f86e5306b/0xcc | - | - |
| 0x20c5d8 _decMB0 | _decMB0 | 991062799b94179e/0x524 | - | - |
| 0x20cb00 decode_motion_vector | decode_motion_vector | b4051f4322c56678/0x88 | - | - |
| 0x20cb88 _motionVectors | _motionVectors | 0841f8bec479a7c7/0x17c | - | - |
| 0x20cd08 _motionVector | _motionVector | 18e5f98e01acfa35/0x13c | - | - |
| 0x20ce48 _sendIpuCommand | _sendIpuCommand | a0e53f073661e774/0x30 | - | - |
| 0x20ce78 _waitIpuIdle | _waitIpuIdle | 9e9db67736688ccd/0xa4 | - | - |
| 0x20cf20 _waitIpuIdle64 | _waitIpuIdle64 | aff8c30f666247a7/0xb0 | - | - |
| 0x20cfd0 _ipuVdec | _ipuVdec | c0bc06b9bda86dda/0x1b4 | - | - |
| 0x20d188 _peepBit | _peepBit | 7cd06e7279858533/0x134 | - | - |
| 0x20d2c0 _flushBuf | _flushBuf | 2219035d590fa055/0x114 | - | - |
| 0x20d3d8 _nextBit | _nextBit | 94c81cc3750b556d/0x168 | - | - |
| 0x20d540 _nextStartCode | _nextStartCode | 84f2c5d84dfebe3a/0x68 | - | - |
| 0x20d5a8 _sliceB | _sliceB | 3732759615dd469c/0x6c | - | - |
| 0x20d618 _nextHeader | _nextHeader | 4a7a0db30370db5a/0x124 | - | - |
| 0x20d740 _pictureHeader | _pictureHeader | 36f16f2c91793aab/0xcc | - | - |
| 0x20d810 _extensionAndUserData | _extensionAndUserData | 3bfab67c8e3c2a84/0xb0 | - | - |
| 0x20d8c0 _pictureCodingExtension | _pictureCodingExtension | 43fb86f926dd77e7/0x22c | - | - |
| 0x20daf0 _extrainfo | _extrainfo | 6f1b36c569fe43aa/0x34 | - | - |
| 0x20db28 _updateTempTackData | _updateTempTackData | e607a3a2011f53ed/0xe0 | - | - |
| 0x20dc08 _groupOfPicturesHeader | _groupOfPicturesHeader | 20e9b76d11c88433/0xe4 | - | - |
| 0x20dcf0 _quantMatrixExtension | _quantMatrixExtension | 5d49cd23ba9f8485/0xac | - | - |
| 0x20dda0 _pictureDisplayExtension | _pictureDisplayExtension | c4608a197336e524/0xf0 | - | - |
| 0x20de90 _copyrightExtension | _copyrightExtension | c3f9851dac575129/0xac | - | - |
| 0x20df40 _decPicture | _decPicture | 03cca2c8266164ed/0xe0 | - | - |
| 0x20e020 _outputFrame | _outputFrame | d948eeb6ac5286c1/0xb8 | - | - |
| 0x20e0d8 _updateRefImage | _updateRefImage | b13df21d952d3f14/0x3dc | - | - |
| 0x20e4b8 _isOutSizeOK | _isOutSizeOK | ebf209c5d7aafa87/0x9c | - | - |
| 0x20e558 _cpr8 | _cpr8 | ac451c7650af8446/0x1ec | - | - |
| 0x20e780 _getPtsDtsFlags | _getPtsDtsFlags | a7d23df77af9d938/0x194 | - | - |
| 0x20e918 _dispRefImage | _dispRefImage | fc6233de6d200426/0x118 | - | - |
| 0x20ea30 _dispRefImageField | _dispRefImageField | d91f2ca32727bd53/0x1c0 | - | - |
| 0x20ebf0 _doCSC | _doCSC | bc8bac99b322284c/0xe8 | - | - |
| 0x20ecd8 _ch3dmaCSC | _ch3dmaCSC | d17fa344f726e06a/0xb8 | - | - |
| 0x20ed90 _doCSC2 | _doCSC2 | d1aeabe713466abc/0x1b0 | - | - |
| 0x20ef40 _csc_storeRefImage | _csc_storeRefImage | 1b1cf44256581a36/0x154 | - | - |

### Sony's libipu: `sdk_libipu.cpp`

| TMB | routine | signature | VP2S | DC |
|---|---|---|---|---|
| 0x20f2a8 sceIpuStopDMA | sceIpuStopDMA | 2aeb411a2cea8cac/0x17c | - | - |
| 0x20f428 sceIpuRestartDMA | sceIpuRestartDMA | 2c52e48db21aaf02/0x1d0 | - | - |
| 0x20f5f8 sceIpuSync | sceIpuSync | 562f34d23eada789/0x68 | - | - |

### Logitech's liblgdev: `sdk_liblgdev.cpp`

| TMB | routine | signature | VP2S | DC |
|---|---|---|---|---|
| 0x20f990 lgDevGetState | lgDevGetState | 88192d222d3791e8/0x30 | - | - |
| 0x20f9c0 lgDevEnumHint | lgDevEnumHint | 98ef922327584121/0x4c | - | - |
| 0x20fa10 lgDevEnumerate | lgDevEnumerate | 7ced5b6316e63785/0x100 | - | - |
| 0x20fb10 lgDevOpen | lgDevOpen | 089be098d3646865/0xe4 | - | - |
| 0x20fbf8 lgDevClose | lgDevClose | a7b2168477e839d5/0xa8 | - | - |
| 0x20fca0 lgDevGetDeviceProperty | lgDevGetDeviceProperty | 701de76391b5a903/0xe8 | - | - |
| 0x20fd88 lgDevSetDeviceProperty | lgDevSetDeviceProperty | 56c8254b82baf1fc/0xc8 | - | - |
| 0x20fe50 lgDevRead | lgDevRead | 2790c4757f30e19c/0x100 | - | - |
| 0x20ff50 lgDevSetForceEffect | lgDevSetForceEffect | f94769344658aad2/0x178 | - | - |
| 0x2100c8 lgDevStartForceEffect | lgDevStartForceEffect | 98eb0dcc8d00c53a/0xb8 | - | - |
| 0x210180 lgDevStopForceEffect | lgDevStopForceEffect | 9c7e30d4e6d94d03/0xb8 | - | - |
| 0x210238 lgDevDestroyForceEffect | lgDevDestroyForceEffect | 941006d9a1563b28/0xb8 | - | - |
| 0x2102f0 lgDevASync | lgDevASync | dbb01fde168d5ae0/0x4c | - | - |
| 0x210340 fnReadEndFunc | fnReadEndFunc | 057266a237afe2c6/0x44 | - | - |
| 0x2103e0 lgDevAEnumHint | lgDevAEnumHint | 4e3843bf8d2b92f6/0xa0 | - | - |
| 0x210480 lgDevARead | lgDevARead | 4e481d508cf8c229/0xc0 | - | - |
| 0x210540 lgDevASetForceEffect | lgDevASetForceEffect | e45f14908820448f/0x148 | - | - |
| 0x210688 lgDevAStartForceEffect | lgDevAStartForceEffect | ed8cd1a720b91204/0x94 | - | - |
| 0x210720 lgDevAStopForceEffect | lgDevAStopForceEffect | d020422aba808ca5/0x94 | - | - |

### Sony's libcdvd (eecdvd.c's N commands): `sdk_libcdvd.cpp`

| TMB | routine | signature | VP2S | DC |
|---|---|---|---|---|
| 0x2113f0 sceCdReadChain | sceCdReadChain_2130 | 47d1556ef4ca2161/0x2e8 | - | - |
| 0x211d40 sceCdStandby | sceCdStandby_2130 | 3196c8a6d3a70d94/0xac | - | - |
| 0x211df0 sceCdStop | sceCdStop_2130 | f1a5e362a2101865/0xb0 | - | - |
| 0x211ea0 sceCdPause | sceCdPause_2130 | f1b954616912c88a/0xac | - | - |

### Sony's libpad: `sdk_libpad.cpp`

| TMB | routine | signature | VP2S | DC |
|---|---|---|---|---|
| 0x204e80 _send_to_iop | _send_to_iop_2130 | 5b76bd02fdd384e6/0x130 | - | - |

### Sony's crt0 and libkernel's glue.c, thread.c: `sdk_libkernel.cpp`

| TMB | routine | signature | VP2S | DC |
|---|---|---|---|---|
| 0x100008 _start | _start | e9c00a0488a4dd80/0xa8 | - | - |
| 0x1000b0 _exit | _exit_2130 | 91dd106b08de1ec8/0x8 | - | - |
| 0x223a60 VSync2 | VSync2_2130 | 1e18e6d2ef953bb5/0x60 | - | - |
| 0x223bf8 sbrk | sbrk_2130 | 2436589968533f6d/0xac | 0x1378e0 fn_1378e0 | - |
| 0x224360 topThread | topThread_2130 | 506cd20613ebe43e/0xd8 | 0x137ee0 fn_137ee0 | - |

### GCC 2.9x's C++ runtime (exception.cc, tinfo.cc, tinfo2.cc, new1.cc, new2.cc): `cxxrt_gcc.cpp`

| TMB | routine | signature | VP2S | DC |
|---|---|---|---|---|
| 0x218840 terminate__Fv | terminate__Fv | 00cf948bd93aae4e/0x18 | - | - |
| 0x218888 unexpected__Fv | terminate__Fv | 00cf948bd93aae4e/0x18 | (as above) | |
| 0x2188a0 __cp_exception_info | __cp_exception_info | e04f8fdc184357d1/0x24 | - | - |
| 0x2188c8 __cp_eh_info | __cp_eh_info | 5533913979c945a3/0x20 | - | - |
| 0x2188e8 __start_cp_handler | __start_cp_handler | 75063875c529225b/0x38 | - | - |
| 0x218920 __eh_alloc | __eh_alloc | 8eab2b81934da55e/0x28 | - | - |
| 0x218968 __cplus_type_matcher | __cplus_type_matcher | a22e8849dd482fc6/0x6c | - | - |
| 0x2189d8 __cp_push_exception | __cp_push_exception | f61b4e1006b87a5f/0x90 | - | - |
| 0x218a68 __cp_pop_exception | __cp_pop_exception | 9a97cf9268a63cea/0xc4 | - | - |
| 0x218b30 __uncatch_exception | __uncatch_exception | 82f511eb40d83b5c/0x30 | - | - |
| 0x218b60 __check_eh_spec | __check_eh_spec | de1e971d249d95ff/0x1b4 | - | - |
| 0x218d18 __throw_bad_cast | __throw_bad_cast | bbeb34045d226f92/0x80 | - | - |
| 0x218d98 __throw_bad_typeid | __throw_bad_cast | bbeb34045d226f92/0x80 | (as above) | |
| 0x218e18 uncaught_exception__Fv | uncaught_exception__Fv | c12cee703a30c5dc/0x34 | - | - |
| 0x218e50 what__C9exception | what__C9exception | 0750cfe05cde93bf/0x28 | - | - |
| 0x218e78 _$_13bad_exception | ___13bad_exception | ca9c4b4e45ef6060/0x30 | - | - |
| 0x218ec0 __tf13bad_exception | __tf13bad_exception | 45d3b5c907bb972d/0x50 | - | - |
| 0x218f10 _$_9exception | ___13bad_exception | ca9c4b4e45ef6060/0x30 | (as above) | |
| 0x218f58 __tf9exception | __tf9exception | 3deae0bfa52d7a31/0x40 | - | - |
| 0x21ac58 __builtin_delete | __builtin_delete | 99f79b09891d01a9/0x78 | - | - |
| 0x21acd0 __builtin_new | __builtin_new | 628dbda5bc848c0c/0x128 | - | - |
| 0x21adf8 _$_9type_info | ___9type_info | 36fc4da2d43dcc50/0x30 | - | - |
| 0x21ae28 __eq__C9type_infoRC9type_info | __eq__C9type_infoRC9type_info | e8caf5b455b2e96d/0x40 | - | - |
| 0x21aed0 dcast__C16__user_type_infoRC9type_infoiPvPC9type_infoT3 | dcast__C16__user_type_infoRC9type_infoiPvPC9type_infoT3 | 723f8b0315dbe633/0x2c | - | - |
| 0x21af00 dcast__C14__si_type_infoRC9type_infoiPvPC9type_infoT3 | dcast__C14__si_type_infoRC9type_infoiPvPC9type_infoT3 | b07c235c1c4f3fdc/0x94 | - | - |
| 0x21af98 dcast__C17__class_type_infoRC9type_infoiPvPC9type_infoT3 | dcast__C17__class_type_infoRC9type_infoiPvPC9type_infoT3 | da33ab3896fe4600/0x1d8 | - | - |
| 0x21b170 __17__class_type_infoPCcPCQ217__class_type_info9base_infoUi | __17__class_type_infoPCcPCQ217__class_type_info9base_infoUi | 028c6caa42fd80a7/0x20 | - | - |
| 0x21b190 __tf17__class_type_info | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21b220 __tf14__si_type_info | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21b290 __16__user_type_infoPCc | __16__user_type_infoPCc | 46a0384752fcad13/0x18 | - | - |
| 0x21b2a8 __tf16__user_type_info | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21b318 _$_10bad_typeid | ___13bad_exception | ca9c4b4e45ef6060/0x30 | (as above) | |
| 0x21b360 __tf10bad_typeid | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21b3b0 _$_8bad_cast | ___13bad_exception | ca9c4b4e45ef6060/0x30 | (as above) | |
| 0x21b3f8 __tf8bad_cast | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21b448 __ne__C9type_infoRC9type_info | __ne__C9type_infoRC9type_info | e1d2796439317212/0x20 | - | - |
| 0x21b488 __tf9type_info | __tf9exception | 3deae0bfa52d7a31/0x40 | (as above) | |
| 0x21b4c8 before__C9type_infoRC9type_info | before__C9type_infoRC9type_info | 0f9c77862c529e2d/0x24 | - | - |
| 0x21b4f0 __throw_type_match_rtti | __throw_type_match_rtti | e114f8f075c4cda7/0x4c8 | - | - |
| 0x21b9b8 __is_pointer__FPv | __is_pointer__FPv | 92e959a85b4258a6/0x50 | - | - |
| 0x21bad0 __dynamic_cast | __dynamic_cast | e1e9f38deba3cb8e/0xac | - | - |
| 0x21bf38 __tf17__array_type_info | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21bfa8 __tf16__ptmd_type_info | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21c018 __tf16__ptmf_type_info | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21c088 __tf16__func_type_info | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21c0f8 __tf19__builtin_type_info | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21c168 __tf16__attr_type_info | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |
| 0x21c1d8 __tf19__pointer_type_info | __tf13bad_exception | 45d3b5c907bb972d/0x50 | (as above) | |

### SGI STL (stl_alloc.h; TMB's map instantiations): `stl_gcc.cpp`

| TMB | routine | signature | VP2S | DC |
|---|---|---|---|---|
| 0x1fa900 _S_oom_malloc__t23__malloc_alloc_template1i0Ui | _S_oom_malloc__t23__malloc_alloc_template1i0Ui | d9d0110d0b4df021/0x64 | - | - |
| 0x1fa968 _S_chunk_alloc__t24__default_alloc_template2b0i0UiRi | _S_chunk_alloc__t24__default_alloc_template2b0i0UiRi | f9476efb4df00da7/0x194 | - | - |
| 0x1fab00 _S_refill__t24__default_alloc_template2b0i0Ui | _S_refill__t24__default_alloc_template2b0i0Ui | e48bedc8b0ad8dc8/0xa0 | - | - |
| 0x1faba0 destroy_node__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs | deallocate__t23__malloc_alloc_template1i0PvUi | efe4fb84103a30a5/0x8 | (as above) | |
| 0x1faba8 _M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs | _M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs | cb268a63aaf7fb2a/0x64 | - | - |
| 0x1fac10 deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUsZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUsZUsUi | deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUsZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUsZUsUi | d50451ceddb8a68e/0x24 | - | - |
| 0x1fac38 _M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUsZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUsZUs | _M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUiZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUiZUs | e75a9d8cb0c7fa9c/0xc | (as above) | |
| 0x1fac48 destroy_node__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUsZUs | deallocate__t23__malloc_alloc_template1i0PvUi | efe4fb84103a30a5/0x8 | (as above) | |
| 0x1fac50 _M_erase__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUsZUs | _M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs | cb268a63aaf7fb2a/0x64 | (as above) | |
| 0x1facb8 _M_insert__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUiZUs | _M_insert__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUiZUs | f56b1c1ea8e6705e/0x374 | - | - |
| 0x1fb030 insert_unique__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsRCt4pair2ZCUiZUs | insert_unique__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsRCt4pair2ZCUiZUs | 5a43cd8ce1e5af80/0x168 | - | - |
| 0x1fb198 _M_insert__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUsZUs | _M_insert__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUsZUs | a43fbd5ae9218b16/0x374 | - | - |
| 0x1fb510 insert_unique__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCt4pair2ZCUsZUs | insert_unique__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCt4pair2ZCUsZUs | 5787ee0d220a2798/0x168 | - | - |
| 0x1fb678 _$_t13_Rb_tree_base2Zt4pair2ZCUsZUsZt9allocator1ZUs | ___t13_Rb_tree_base2Zt4pair2ZCUiZUsZt9allocator1ZUs | 72a55c57fe6d9fbf/0x50 | (as above) | |
| 0x1fb6c8 _$_t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUs | ___t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUs | 80afeba07b5267e1/0x64 | (as above) | |
| 0x1fb730 _$_t3map4ZUsZUsZt4less1ZUsZt9allocator1ZUs | ___t3map4ZUsZUsZt4less1ZUsZt9allocator1ZUs | f6e14b0fa3a1933b/0x50 | - | - |
| 0x1fb780 _GLOBAL_$D$texmDupMap | _GLOBAL__D_texmDupMap | b917e94e9be8f0d6/0x10 | - | - |
| 0x1fb790 _$_t9allocator1Zt4pair2ZCUsZUs | ___t9allocator1Zt4pair2ZCUsZUs | a1887811f592593b/0x1c | - | - |
| 0x1fb7b0 _GLOBAL_$I$texmDupMap | _GLOBAL__I_texmDupMap | a5583f4effb49180/0x98 | - | - |
| 0x1fb848 _$_t9allocator1Zt4pair2ZCUiZUs | ___t9allocator1Zt4pair2ZCUsZUs | a1887811f592593b/0x1c | (as above) | |
| 0x1fb868 _M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUiZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUiZUs | _M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUiZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUiZUs | e75a9d8cb0c7fa9c/0xc | - | - |
| 0x1fb878 deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUiZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUiZUsUi | deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUiZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUiZUsUi | 35a3580852984bca/0x24 | - | - |
| 0x1fb8a0 deallocate__t24__default_alloc_template2b0i0PvUi | deallocate__t24__default_alloc_template2b0i0PvUi | 997b1e40f6b125a9/0x40 | - | - |
| 0x1fb8e0 deallocate__t23__malloc_alloc_template1i0PvUi | deallocate__t23__malloc_alloc_template1i0PvUi | efe4fb84103a30a5/0x8 | 0x100218 thunk_FUN_00141958, 0x141898 thunk_FUN_00140cf8 | - |
| 0x1fb8e8 _$_t3map4ZUiZUsZt4less1ZUiZt9allocator1ZUs | ___t3map4ZUsZUsZt4less1ZUsZt9allocator1ZUs | f6e14b0fa3a1933b/0x50 | (as above) | |
| 0x1fb938 _$_t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUs | ___t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUs | 80afeba07b5267e1/0x64 | - | - |
| 0x1fb9a0 _$_t13_Rb_tree_base2Zt4pair2ZCUiZUsZt9allocator1ZUs | ___t13_Rb_tree_base2Zt4pair2ZCUiZUsZt9allocator1ZUs | 72a55c57fe6d9fbf/0x50 | - | - |

### libgcc2.c: `libgcc2.cpp`

| TMB | routine | signature | VP2S | DC |
|---|---|---|---|---|
| 0x216770 __do_global_dtors | __do_global_dtors | 2268e9cc19a182c8/0x54 | - | - |
| 0x2167c8 __do_global_ctors | __do_global_ctors | 8cc28ff4f2f5b1bc/0xb0 | - | - |
| 0x216878 __main | __main | cf36b550ea6fcce7/0x20 | - | - |
| 0x217808 exit | exit_gcc | 9e1d18806c21fe8a/0x30 | 0x124f70 exit | - |
| 0x217838 __fixsfdi | __fixsfdi | 6e311dd21487ab6f/0x3c | - | - |
| 0x217a08 __floatdisf | __floatdisf | 6243b25a1c1415f9/0xe0 | 0x125220 fn_125220 | - |

### newlib (powf, __ieee754_powf, rint, _vfprintf_r): `newlib.cpp`

| TMB | routine | signature | VP2S | DC |
|---|---|---|---|---|
| 0x213dc8 powf | powf | 6b69a75f3f116a10/0x508 | 0x12e6c0 fn_12e6c0 | - |
| 0x2149d8 __ieee754_powf | __ieee754_powf | 635d79ab9c2893b3/0x88c | - | - |
| 0x216390 rint | rint | a42fe31a2959300e/0x1fc | 0x12d6e8 fn_12d6e8 | - |
| 0x21e408 _vfprintf_r | _vfprintf_r_gcc | 1401aed03aabcc7b/0x1518 | - | - |

## Step 4: TMB's hand-written library routines

The library functions TMB's decomp had written by hand (its `decomp/src`, not lifted) that no shared routine bound: written the same way as step 3, from TMB's generated code, so TMB can drop its copies. GCC 2.9x's RTTI (`tinfo.cc`, `tinfo2.cc`: the `__rtti_*` placement constructors and the builtin types' `__tf*`), two exception constructors, placement new, newlib's `atexit` and `finitef`, and the STL instantiations TMB's string and map code use. 39 functions, 14 routines (the 17 `__tf*` share one signature).

| TMB | routine | file | signature | VP2S | DC |
|---|---|---|---|---|---|
| 0x1c11d0 lexicographical_compare__H2ZPCScZPCSc_X01X01X11X11_b | lexicographical_compare__H2ZPCScZPCSc_X01X01X11X11_b | `stl_gcc.cpp` | 54a28cb4c03ed53b/0x68 | - | - |
| 0x1c1238 __lexicographical_compare_3way__H2ZPCScZPCSc_X01X01X11X11_i | __lexicographical_compare_3way__H2ZPCScZPCSc_X01X01X11X11_i | `stl_gcc.cpp` | 5c81bfdb6f68f68f/0x68 | - | - |
| 0x1c12a0 find__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCUs | find__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCUs | `stl_gcc.cpp` | 18e46593f276f90a/0x6c | - | - |
| 0x216590 finitef | finitef | `newlib.cpp` | 92b084b000d4fd36/0x24 | 0x12dcc8 fn_12dcc8 | - |
| 0x218ea8 __13bad_exception | __13bad_exception | `cxxrt_gcc.cpp` | 3e0bf07d7eb25c3a/0x14 | - | - |
| 0x218f40 __9exception | __13bad_exception | `cxxrt_gcc.cpp` | 3e0bf07d7eb25c3a/0x14 | (as above) | |
| 0x21abb8 __vn__FUiPv | __vn__FUiPv | `cxxrt_gcc.cpp` | c2a4f98e0d416011/0x8 | 0x1266d0 fn_1266d0, 0x127398 fn_127398, 0x133388 fn_133388 | - |
| 0x21abc0 __nw__FUiPv | __vn__FUiPv | `cxxrt_gcc.cpp` | c2a4f98e0d416011/0x8 | (as above) | |
| 0x21ae68 __rtti_class | __rtti_class | `cxxrt_gcc.cpp` | b46783c1c70fcea0/0x24 | - | - |
| 0x21ae90 __rtti_si | __rtti_si | `cxxrt_gcc.cpp` | ed1f2f170cea3668/0x20 | - | - |
| 0x21aeb0 __rtti_user | __rtti_user | `cxxrt_gcc.cpp` | 02190efc1514740b/0x1c | - | - |
| 0x21b200 __14__si_type_infoPCcRC16__user_type_info | __14__si_type_infoPCcRC16__user_type_info | `cxxrt_gcc.cpp` | de328e0451354d6c/0x1c | - | - |
| 0x21b348 __10bad_typeid | __13bad_exception | `cxxrt_gcc.cpp` | 3e0bf07d7eb25c3a/0x14 | (as above) | |
| 0x21b3e0 __8bad_cast | __13bad_exception | `cxxrt_gcc.cpp` | 3e0bf07d7eb25c3a/0x14 | (as above) | |
| 0x21b468 name__C9type_info | name__C9type_info | `cxxrt_gcc.cpp` | 5a5fcf61b11d0c12/0x8 | - | - |
| 0x21ba08 __rtti_ptr | __rtti_si | `cxxrt_gcc.cpp` | ed1f2f170cea3668/0x20 | (as above) | |
| 0x21ba28 __rtti_attr | __rtti_attr | `cxxrt_gcc.cpp` | 370585eec71c2b10/0x24 | - | - |
| 0x21ba50 __rtti_func | __rtti_user | `cxxrt_gcc.cpp` | 02190efc1514740b/0x1c | (as above) | |
| 0x21ba70 __rtti_ptmf | __rtti_user | `cxxrt_gcc.cpp` | 02190efc1514740b/0x1c | (as above) | |
| 0x21ba90 __rtti_ptmd | __rtti_user | `cxxrt_gcc.cpp` | 02190efc1514740b/0x1c | (as above) | |
| 0x21bab0 __rtti_array | __rtti_user | `cxxrt_gcc.cpp` | 02190efc1514740b/0x1c | (as above) | |
| 0x21bb80 __tfv | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | - | - |
| 0x21bbb8 __tfx | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bbf0 __tfl | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bc28 __tfi | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bc60 __tfs | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bc98 __tfb | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bcd0 __tfc | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bd08 __tfw | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bd40 __tfr | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bd78 __tfd | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bdb0 __tff | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bde8 __tfUi | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21be20 __tfUl | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21be58 __tfUx | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21be90 __tfUs | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bec8 __tfUc | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21bf00 __tfSc | __tfv | `cxxrt_gcc.cpp` | 28b4549aad652476/0x34 | (as above) | |
| 0x21c268 atexit | atexit | `newlib.cpp` | 935d5cab43b63c91/0x98 | - | - |
