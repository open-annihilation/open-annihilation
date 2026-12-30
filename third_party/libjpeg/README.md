# IJG libjpeg

The Independent JPEG Group's JPEG library, release 6b of 27 March 1998,
which decodes JPEG pictures.

- Source: <https://www.ijg.org/files/jpegsrc.v6b.tar.gz>, release 6b,
  SHA-256
  `75c3ec241e9996504fe02a9ed4d12f16b74ade713972f3db9e65ce95cd27e35d`
  (613,261 bytes). The library sources copied from `jpeg-6b/` are listed
  below, each with the SHA-256 `shasum -a 256` prints. The sample
  programs, the makefiles and the configuration scripts are not copied.
- `README` is the archive's README, unaltered. The licence text is also
  in [`licenses/IJG-libjpeg.txt`](../../licenses/IJG-libjpeg.txt).
- Licence: the Independent JPEG Group's terms (SPDX `IJG`).
- `jconfig.h` is not in the archive. It is `jconfig.cfg` filled in for a
  hosted C compiler: prototypes, unsigned char and unsigned short,
  `<stddef.h>` and `<stdlib.h>`, no far pointers, no short external
  names, and an arithmetic right shift. `jmorecfg.h` keeps 8-bit samples.
  SHA-256 `241627dffb14819a89360fb4e6176ac45d5913458d5e443b2174069744028904`.
  That is the one file this tree adds. Every other file is unchanged.

The JPEG reader compiles the decoder, the files the decoder shares with
the encoder (`jcomapi.c`, `jerror.c`, `jutils.c`, `jmemmgr.c`,
`jmemnobs.c` and the headers), and not the encoder (`jc*.c`, `jfdct*.c`,
`jdatadst.c`). `jmemnobs.c` is the memory manager that keeps no temporary
files. The encoder sources stay so the copy is the 6b library. The
sources warn under a current compiler (unused parameters, and shifts of
a negative value in the Huffman tables). A build of them turns those
warnings off, as the other vendored libraries do, and does not change
the sources.

```
4cf9c190f184019b61c36bcc49d4a24ffeb2a838c6f1690d6c4db14cfb2d0478  third_party/libjpeg/README
5d7e394ac763f51bb13d6f049c65888d3b106bf54c01253807647745acdf6eac  third_party/libjpeg/jcapimin.c
371517d8285ca47d286be53a6c1bf8f1a0372e12e6e7f7c84b324d7f441b6581  third_party/libjpeg/jcapistd.c
3ae6713a9b2a3fe717703dcdcb37f5dfdf123c19736207b71c132c4e1caa7099  third_party/libjpeg/jccoefct.c
2c2b7417c2da845e5dcd959b4fb6264b8848c0de689d95dcc2a5b407ecaba5b5  third_party/libjpeg/jccolor.c
58adbdb02c125057964569e56fad59df8dc7d61e751a476006c34e24c030d1dd  third_party/libjpeg/jcdctmgr.c
1255c27a8fae13ad2b53d5fa17697b3b7cdb4983f6bdbf96876326189d2efba0  third_party/libjpeg/jchuff.c
0aa206ea4abf0e68df14745c114fbe1db7705ce5c881b0964babf5acfbc38764  third_party/libjpeg/jchuff.h
31aa9f72d8e6250790328512ae9c646b3c2b32887f79fa3df01af7d5345e061c  third_party/libjpeg/jcinit.c
a51f469b02429189ad0c5a52fb2d789d7025c1802b87168a9fe9180fc135c07e  third_party/libjpeg/jcmainct.c
c4eadb83aeaa63df9a17364fbddb1df1b96fb1281f2d395dff6ec8371373cfcc  third_party/libjpeg/jcmarker.c
44a467046fc8eee886359e1c738fb8289a5bb3533b06de62d332d5b409ddfb2b  third_party/libjpeg/jcmaster.c
d8a79c2a19310e0bc918324d7174a1e1bc1b9e316f63fd90449abf46c041711d  third_party/libjpeg/jcomapi.c
c24c98d067ba1424a578e91a0ab584533983eafbcc399d681895974225478629  third_party/libjpeg/jcparam.c
7a428d6d13f786ba53d200ba96ab1fa3ff9f7dad61737ad96f3ce199b748c367  third_party/libjpeg/jcphuff.c
4713a51fd7ecb9cc7c7162b30bc26243342361a4e083f43f2afbd10e977a92fc  third_party/libjpeg/jcprepct.c
8e0b73f54bafcd87f7117795de04987eb1a5a3ac74fb8d256833ceb59f8b31d4  third_party/libjpeg/jcsample.c
d548e4aea1e85dfd37ac1bf359df768480c82927a52ecd2356ef1ca0987f51a9  third_party/libjpeg/jctrans.c
4f6e8865e4ef356b90131327f6fa847fb12e8ef03e823bde946d3e2f9d9356c3  third_party/libjpeg/jdapimin.c
1b062e70e891819f4603f83baf49462ea737255a0c39df3ef941ef543f94fbab  third_party/libjpeg/jdapistd.c
733388bac2d58328f8918d23ddfc9f1fc3d60b8a97ad90eb057920005c23cfc7  third_party/libjpeg/jdatadst.c
4de71c25304b1c3a2f19f62ba176122db78c4ac7147c2fc3fdf92532dce8f80d  third_party/libjpeg/jdatasrc.c
d84af1a89ea5f91d68607d5620a492f986b7515c141bc3666c5a70dc44df57db  third_party/libjpeg/jdcoefct.c
de64bfa0416fa45c8a55cec82c7da468b329c3c3fc9cc55eb5f56509a80332cf  third_party/libjpeg/jdcolor.c
4cde9d7c12ffc920e1dd525c6b7f41f88a3ea573af8c66a4b6d0d6ed3d7fd770  third_party/libjpeg/jdct.h
f50d9b1414b44782d4ef46761a53f930b06764468b4cbbf0bf0761ac0751defd  third_party/libjpeg/jddctmgr.c
980d1bdeb8bc631a3528560a4f01bfae28efd8f3ecce4a76d32c97a71e6d1f52  third_party/libjpeg/jdhuff.c
9474219e38bd98af7fd427e25462857854f3391fe4eaf329a0d0cb5e438e56f3  third_party/libjpeg/jdhuff.h
f1f6b042aa907fe622aa7c94b21d71e61f7f306e10988148c42cc7d50f667e76  third_party/libjpeg/jdinput.c
f9a8331d0a58f6ae74bbfc27e9640d66afb067793586358e0bb47bdb7cb754df  third_party/libjpeg/jdmainct.c
1200c42679f318768025f8e45457d02c5ce5dfecbd72b37dc0bd1da9adb4dba0  third_party/libjpeg/jdmarker.c
c9f18a007511047a50db0b14c54e4d88c279571ec36824b70c3c20232ef7a8fe  third_party/libjpeg/jdmaster.c
a47ca108ebf955104abbe3f9a64383532be2c70c6f956b5844b412f151f50453  third_party/libjpeg/jdmerge.c
75db83bd4bf1f3f6f6fe7b1d2e195efcf5e3ab65597089807aaeeffbdb013627  third_party/libjpeg/jdphuff.c
f873dd3a08eedee9a32c1e343cfbdc3380d2e245e1eab2c416d4e1a62cc9586e  third_party/libjpeg/jdpostct.c
acca64d28c61b87e77993dd0bd51d089ecd68f8989f93e7d17156314ca58670d  third_party/libjpeg/jdsample.c
c97867f861168d81844a9c9fd8c0b643ce835534a605a93aaab758ec36c56d8a  third_party/libjpeg/jdtrans.c
f215cc7948e628f4b3bf1f153ce1f460a65b0c4f9b5d4967e9cdc7ad95a3e265  third_party/libjpeg/jerror.c
324f058e0dc17408ea83a8d47d0a7a1f6ba7553d653f709a9be275971f539fec  third_party/libjpeg/jerror.h
07c7ec15785f5709515424da1b45deacfa822197b761e319f45fbaa45e17caf9  third_party/libjpeg/jfdctflt.c
1c28ec690d4a69bdc285eac01bef668e31866ad0018fe9b4f68bcdce8a9ec044  third_party/libjpeg/jfdctfst.c
807dd95d59692db94d2fa23557d8a16e2a20cb4d851ba5a82f26fa1a674b52c8  third_party/libjpeg/jfdctint.c
0988f6ba29f57b691dabdd3f0541839fb651dc74abd36c395130b12a30937155  third_party/libjpeg/jidctflt.c
c864b3dcfe494f9c8bda25a6fa5fc0a330e636b32eb4bcb6febe8cb01ed1d433  third_party/libjpeg/jidctfst.c
3b7123ba9a66c10eb1f96d7432637b051278f3538d1b06884f9d21a39fd78f9a  third_party/libjpeg/jidctint.c
df25adc646b0fdd69aed54361928aeb36972a8293c917f8ec1b0d62e8f764252  third_party/libjpeg/jidctred.c
a6433e5ea0030f4bffd41bcc2f064008afd79de4270cf28494bd43d2fbc5da06  third_party/libjpeg/jinclude.h
2b57e48bb6dd369c2d46e5827cd1e2553d50e02b062d94c2c17725ca26b642e3  third_party/libjpeg/jmemmgr.c
0605c64556d298071473fc245fa9d83cf10b60022d5c5d2821a846b94aa1a9fb  third_party/libjpeg/jmemnobs.c
dbe87b534bc93f9ea54492589e69307b492aff8a377fa3c9c8b54a54de488397  third_party/libjpeg/jmemsys.h
262138c3433e81e84e9f6811b38b5dc63e6f161e9b952afb0ff61b4a39b697a9  third_party/libjpeg/jmorecfg.h
f2fbbf47da9fe7cc9e4813235d71e1252ec4662e3ecb8823bd4d499492125153  third_party/libjpeg/jpegint.h
b34b3d9897820302cc23ba60217157f75e03db8c537a7d4703ff0bc8c9fc048b  third_party/libjpeg/jpeglib.h
556df5715cf5d915e5190066ff4e542a9911b651e45b34d322a6f6c2b0098fbc  third_party/libjpeg/jquant1.c
9b6844e18480d7003618e8f473a0900743d15fc8516aee7229a77adce470eb0b  third_party/libjpeg/jquant2.c
2cab735c6ea1bca55f4c94a72c73035a0a161378403a6bd849b350df71db92d6  third_party/libjpeg/jutils.c
7a8c12a9d52f62342b46b64a8d91d148ae7b0398e9663ad03da3e0b882cd2f14  third_party/libjpeg/jversion.h
```
