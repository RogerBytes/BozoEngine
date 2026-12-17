| # | op | a | b | to nearest (even) | toward zero | one guard bit, then toward zero |
|---|---|---|---|---|---|---|
| 1 | add | 3f800000 | 33c00000 | 3f800001 | 3f800000 | 3f800000 |
| 2 | add | 3f800000 | 33a00000 | 3f800001 | 3f800000 | 3f800000 |
| 3 | add | 3f800001 | 33800000 | 3f800002 | 3f800001 | 3f800001 |
| 4 | add | 3f800000 | 34400000 | 3f800002 | 3f800001 | 3f800001 |
| 5 | sub | 3f800000 | 33c00000 | 3f7ffffe | 3f7ffffe | 3f7fffff |
| 6 | sub | 3f800000 | 33a00000 | 3f7fffff | 3f7ffffe | 3f7fffff |
| 7 | add | 3f59a903 | 3d23d70a | 3f63e674 | 3f63e673 | 3f63e673 |
| 8 | mul | 3f599999 | 3f599999 | 3f38f5c2 | 3f38f5c1 | - |
| 9 | mul | 3fc00001 | 3fc00001 | 40100002 | 40100001 | - |
| 10 | mul | 3f800001 | 3fffffff | 40000000 | 40000000 | - |
| 11 | mul | 3f800000 | 3fffffff | 3fffffff | 3fffffff | - |
| 12 | mul | 3fffffff | 3f800000 | 3fffffff | 3fffffff | - |

Accumulator sequence (VU0, the LERP lines): ACC = a; ACC -= a*t; r = ACC + b*t, each product and sum rounded by the rule (a model: the VU0 may keep ACC wider)

| # | a | b | t | to nearest (even) | toward zero |
|---|---|---|---|---|---|
| 13 | 401147ae | 40114000 | 3e4ccccd | 40114625 | 40114624 |
| 14 | 3fb70a3c | 3fb70000 | 3f000001 | 3fb7051e | 3fb7051e |
| 15 | 3f800000 | 40000000 | 3eaaaaab | 3faaaaaa | 3faaaaaa |
