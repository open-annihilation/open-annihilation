// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Names, sizes and SHA-256s of the built-in bundles and the three
// Commander Pack installers. Included by content_bundles.cpp.

constexpr std::string_view k_src_rev31_gp3[]{"rev31.gp3"};
constexpr oa::base::sha256::Digest k_dig_rev31_gp3[]{oa::base::sha256::parse_hex(
    "fa0da77b8fb4400ce606995703dec42eeab5b05d04ca8c0e43be324f04ce0441").value()};
constexpr std::string_view k_src_totala1_hpi[]{oa::platform::total_annihilation().marker_file};
constexpr oa::base::sha256::Digest k_dig_totala1_hpi[]{oa::base::sha256::parse_hex(
    "c3890a78e627e6e334f671f65ec418cd40d15ad2ad4110e931bb3dfced0814c3").value()};
constexpr std::string_view k_src_totala2_hpi[]{"totala2.hpi"};
constexpr oa::base::sha256::Digest k_dig_totala2_hpi[]{oa::base::sha256::parse_hex(
    "043e321169f73157812ec8e65b5fae29898ae3f41e527bc419801d18cf0cbe63").value()};
constexpr std::string_view k_src_Data_1_ZRB[]{"Data/1.ZRB"};
constexpr oa::base::sha256::Digest k_dig_Data_1_ZRB[]{oa::base::sha256::parse_hex(
    "a4231eda0e5d65848264fe6c24904f9f3b3e1ca2017287e84b6a11c2d861669f").value()};
constexpr std::string_view k_src_Data_2_zrb[]{"Data/2.zrb"};
constexpr oa::base::sha256::Digest k_dig_Data_2_zrb[]{oa::base::sha256::parse_hex(
    "523a5dbfeb9f775881ff12bd7f0fe240d0ace1f69dfe3c17d1c7a7d2c3f2d14f").value()};
constexpr std::string_view k_src_Data_5_zrb[]{"Data/5.zrb"};
constexpr oa::base::sha256::Digest k_dig_Data_5_zrb[]{oa::base::sha256::parse_hex(
    "d1363691fe62e85f5f2b7047392a37dbd9b20b673fd52cd5834bcc730ad99458").value()};
constexpr std::string_view k_src_totala4_hpi[]{"totala4.hpi"};
constexpr oa::base::sha256::Digest k_dig_totala4_hpi[]{oa::base::sha256::parse_hex(
    "8c0ffa68ca8a0ff0a6e0eda98d232a9876cb0551f151a7c43415df0153e27810").value()};
constexpr std::string_view k_src_Data_3_ZRB[]{"Data/3.ZRB"};
constexpr oa::base::sha256::Digest k_dig_Data_3_ZRB[]{oa::base::sha256::parse_hex(
    "2f641407c59b566d21d57922f368b012807ad4e4c6718843409ef7a2c41cdcb1").value()};
constexpr std::string_view k_src_Data_4_ZRB[]{"Data/4.ZRB"};
constexpr oa::base::sha256::Digest k_dig_Data_4_ZRB[]{oa::base::sha256::parse_hex(
    "4fa980819dc933ab9635256a8ba627625dbef91df75d2486aa130f7ede37ceab").value()};
constexpr std::string_view k_src_ccdata_ccx[]{"ccdata.ccx"};
constexpr oa::base::sha256::Digest k_dig_ccdata_ccx[]{oa::base::sha256::parse_hex(
    "981cf35f05979e800468e9e7b480e474ee626e7b5d1c721103bc69a66ee0aed8").value()};
constexpr std::string_view k_src_ccmaps_ccx[]{"ccmaps.ccx"};
constexpr oa::base::sha256::Digest k_dig_ccmaps_ccx[]{oa::base::sha256::parse_hex(
    "43b0029b3943edb290487d055e2b3c6df12f7d02ebf33ab5f2dda6fb33ccc70e").value()};
constexpr std::string_view k_src_ccmiss_ccx[]{"ccmiss.ccx"};
constexpr oa::base::sha256::Digest k_dig_ccmiss_ccx[]{oa::base::sha256::parse_hex(
    "b51a881f9e333ea1a65a091d8a55eca7711755929e040e26a1c70a567c5407ec").value()};
constexpr std::string_view k_src_btdata_ccx[]{"btdata.ccx"};
constexpr oa::base::sha256::Digest k_dig_btdata_ccx[]{oa::base::sha256::parse_hex(
    "bc72cf10922f78965e9d95a01acbe4393ab3c7f22ebdbf119f356225ee05ef59").value()};
constexpr std::string_view k_src_btmaps_ccx[]{"btmaps.ccx"};
constexpr oa::base::sha256::Digest k_dig_btmaps_ccx[]{oa::base::sha256::parse_hex(
    "896b2db7be849a9fdab9f87aac6bd89f67adce6083c0a13c8e0233a92faaecc9").value()};
constexpr std::string_view k_src_tactics1_hpi[]{"tactics1.hpi"};
constexpr oa::base::sha256::Digest k_dig_tactics1_hpi[]{oa::base::sha256::parse_hex(
    "89db2522cfc50c34e1ceecd61e44dfd4e29655d38daca5c59f71168893427229").value()};
constexpr std::string_view k_src_tactics2_hpi[]{"tactics2.hpi"};
constexpr oa::base::sha256::Digest k_dig_tactics2_hpi[]{oa::base::sha256::parse_hex(
    "9559aa40ee823b927fa8cba217426e10159d2f200e39558aa1a69824f5eb80dd").value()};
constexpr std::string_view k_src_tactics3_hpi[]{"tactics3.hpi"};
constexpr oa::base::sha256::Digest k_dig_tactics3_hpi[]{oa::base::sha256::parse_hex(
    "076fa8de92e5cabe4cb5905ed736591a703d2f2cda157c44abdbfcb6eec120b5").value()};
constexpr std::string_view k_src_tactics4_hpi[]{"tactics4.hpi"};
constexpr oa::base::sha256::Digest k_dig_tactics4_hpi[]{oa::base::sha256::parse_hex(
    "d850baeb2eb29dc2a3f736c780fe8726bf93fc1dd901c654dd769940199708f9").value()};
constexpr std::string_view k_src_tactics5_hpi[]{"tactics5.hpi"};
constexpr oa::base::sha256::Digest k_dig_tactics5_hpi[]{oa::base::sha256::parse_hex(
    "0ca2653775308bc23058f09b7dccd6f057b630b1398c6f3ad6f96a78173c2bd0").value()};
constexpr std::string_view k_src_tactics6_hpi[]{"tactics6.hpi"};
constexpr oa::base::sha256::Digest k_dig_tactics6_hpi[]{oa::base::sha256::parse_hex(
    "3328e6c13bd5e45005db7f418c9efa42fb95d566935f1ed72152f017a41b91a2").value()};
constexpr std::string_view k_src_tactics7_hpi[]{"tactics7.hpi"};
constexpr oa::base::sha256::Digest k_dig_tactics7_hpi[]{oa::base::sha256::parse_hex(
    "ed343078a7a294710f9dc4ccb6914c48ae40d430c48201270e809fe14e04287e").value()};
constexpr std::string_view k_src_tactics8_hpi[]{"tactics8.hpi"};
constexpr oa::base::sha256::Digest k_dig_tactics8_hpi[]{oa::base::sha256::parse_hex(
    "7420f0adf9a0f67c3851e0ba4a35a3334b313048f063ec67a2832779af75a35e").value()};
constexpr std::string_view k_src_music_0_mp3[]{"music/0.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_0_mp3[]{oa::base::sha256::parse_hex(
    "e313414cdae891f864f023b4a2d7c789c1cdefb0f5ca18a62db529401745b4f8").value()};
constexpr std::string_view k_src_music_1_mp3[]{"music/1.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_1_mp3[]{oa::base::sha256::parse_hex(
    "0aefb081d84d0ccca58a976ce3b255cf5db6118d5d49e4a0c06f7cd9e127b0c4").value()};
constexpr std::string_view k_src_music_2_mp3[]{"music/2.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_2_mp3[]{oa::base::sha256::parse_hex(
    "743e6e05d605c38799f850726c62bdb309dd7a8b863f104c6c33951f7d62f114").value()};
constexpr std::string_view k_src_music_3_mp3[]{"music/3.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_3_mp3[]{oa::base::sha256::parse_hex(
    "e9105c719821be1d3241ba7ac2d021d75b8600278138dc46a66e7f88728dd8e1").value()};
constexpr std::string_view k_src_music_4_mp3[]{"music/4.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_4_mp3[]{oa::base::sha256::parse_hex(
    "2624942ca6b3ce59b3a33542b7aa63859169fefb4cc8c07140bc1bae02315f9f").value()};
constexpr std::string_view k_src_music_5_mp3[]{"music/5.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_5_mp3[]{oa::base::sha256::parse_hex(
    "49b176cfde28150783ead3967b2c03c05064918db018d469a8988e5d843c5e1d").value()};
constexpr std::string_view k_src_music_6_mp3[]{"music/6.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_6_mp3[]{oa::base::sha256::parse_hex(
    "b9206d06c005f6ff2f4165998e0e9be6c48f9ebc52fa4da0a92d548979530266").value()};
constexpr std::string_view k_src_music_7_mp3[]{"music/7.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_7_mp3[]{oa::base::sha256::parse_hex(
    "30c677d4e291c39da39a7956fdbe67d7459d4b0d49fe10f0fd98bcf80f43e9b5").value()};
constexpr std::string_view k_src_music_8_mp3[]{"music/8.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_8_mp3[]{oa::base::sha256::parse_hex(
    "29d5c3c20eb9e830c2e4cba5becc8403ef4b146a6fdf95f197e91c4537e89c9c").value()};
constexpr std::string_view k_src_music_9_mp3[]{"music/9.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_9_mp3[]{oa::base::sha256::parse_hex(
    "e313414cdae891f864f023b4a2d7c789c1cdefb0f5ca18a62db529401745b4f8").value()};
constexpr std::string_view k_src_music_10_mp3[]{"music/10.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_10_mp3[]{oa::base::sha256::parse_hex(
    "0aefb081d84d0ccca58a976ce3b255cf5db6118d5d49e4a0c06f7cd9e127b0c4").value()};
constexpr std::string_view k_src_music_11_mp3[]{"music/11.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_11_mp3[]{oa::base::sha256::parse_hex(
    "2e6bf195f83c3e09db8e87c9d623133011b5c9d614220a69a52cc36241ac93a8").value()};
constexpr std::string_view k_src_music_12_mp3[]{"music/12.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_12_mp3[]{oa::base::sha256::parse_hex(
    "d2363cc835b0dbd982651190344daa19befd7b475a7c9e32b3904ba2be028cb1").value()};
constexpr std::string_view k_src_music_13_mp3[]{"music/13.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_13_mp3[]{oa::base::sha256::parse_hex(
    "11da74d739bc7b6506f0c5a650cbfcf5380de74effb1ef670c3621225d839845").value()};
constexpr std::string_view k_src_music_14_mp3[]{"music/14.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_14_mp3[]{oa::base::sha256::parse_hex(
    "c95b925960f72648132e71aecbaf4dc12f4b1ff959ad917bdae655adea06b7ee").value()};
constexpr std::string_view k_src_music_15_mp3[]{"music/15.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_15_mp3[]{oa::base::sha256::parse_hex(
    "4efe024187019a78eaa47185ceb520ee88841c89f5146dcc2211a5fc569a1007").value()};
constexpr std::string_view k_src_music_16_mp3[]{"music/16.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_16_mp3[]{oa::base::sha256::parse_hex(
    "58576aefb1ce4ed5cfa62ea152e6a6ba54fddcb3f39b67b44fb4e9462b6bc2d5").value()};
constexpr std::string_view k_src_music_17_mp3[]{"music/17.mp3"};
constexpr oa::base::sha256::Digest k_dig_music_17_mp3[]{oa::base::sha256::parse_hex(
    "f16bb2801f58678a598bc178ad678aa942697548e86f8af07f8769acb6b051c6").value()};
constexpr std::string_view k_src_AFark_ufo[]{"AFark.ufo"};
constexpr oa::base::sha256::Digest k_dig_AFark_ufo[]{oa::base::sha256::parse_hex(
    "8a713a677e02ec2850507e91d556b69d0159732281ba4afa381362e20845c3ee").value()};
constexpr std::string_view k_src_AFlea_ufo[]{"AFlea.ufo"};
constexpr oa::base::sha256::Digest k_dig_AFlea_ufo[]{oa::base::sha256::parse_hex(
    "3504018b73524c381b00fc46f0e3162130597f3baf07b2e7d584534f08021fec").value()};
constexpr std::string_view k_src_AScarab_ufo[]{"AScarab.ufo"};
constexpr oa::base::sha256::Digest k_dig_AScarab_ufo[]{oa::base::sha256::parse_hex(
    "cd7a362f1a8705fbebb6ae609c377b1768b6fb09a22192f453348515c8931068").value()};
constexpr std::string_view k_src_Cormabm_ufo[]{"Cormabm.ufo"};
constexpr oa::base::sha256::Digest k_dig_Cormabm_ufo[]{oa::base::sha256::parse_hex(
    "44dd8d03089fccbf1b5ca4004e3d4160e1f10c2dadc247ed01aeef1d2909b61a").value()};
constexpr std::string_view k_src_CorNecro_ufo[]{"CorNecro.ufo"};
constexpr oa::base::sha256::Digest k_dig_CorNecro_ufo[]{oa::base::sha256::parse_hex(
    "8492c9372f89243b48956bde26b69018edb47d00923bbf74f2c0c33d430229ed").value()};
constexpr std::string_view k_src_corplas_ufo[]{"corplas.ufo"};
constexpr oa::base::sha256::Digest k_dig_corplas_ufo[]{oa::base::sha256::parse_hex(
    "fd470a472796c0f8f807d0bc5fb1b312c94751337f0af02d6880a0a1bffe7ba8").value()};
constexpr std::string_view k_src_worlds_hpi[]{"worlds.hpi"};
constexpr oa::base::sha256::Digest k_dig_worlds_hpi[]{oa::base::sha256::parse_hex(
    "71e7afc84239fb6753e02d3c79c6e9a8d4ad0071ae995756e84870934026962e").value()};
constexpr std::string_view k_src_TADemo_hpi[]{"TADemo.hpi"};
constexpr oa::base::sha256::Digest k_dig_TADemo_hpi[]{oa::base::sha256::parse_hex(
    "fd53a2637ecf8fb5ca6d2c02a34b4ef783a4441f8be070137276afc4d5627e1e").value()};

constexpr ContentFile k_files_totala[]{
    ContentFile{"rev31.gp3", k_src_rev31_gp3, 5481280, k_dig_rev31_gp3},
    ContentFile{oa::platform::total_annihilation().marker_file, k_src_totala1_hpi, 32311035,
                k_dig_totala1_hpi},
    ContentFile{"totala2.hpi", k_src_totala2_hpi, 98009698, k_dig_totala2_hpi},
    ContentFile{"Data/1.zrb", k_src_Data_1_ZRB, 6919100, k_dig_Data_1_ZRB},
    ContentFile{"Data/2.zrb", k_src_Data_2_zrb, 41229000, k_dig_Data_2_zrb},
    ContentFile{"Data/5.zrb", k_src_Data_5_zrb, 34875360, k_dig_Data_5_zrb},
};

constexpr ContentFile k_files_campaign[]{
    ContentFile{"totala4.hpi", k_src_totala4_hpi, 147577290, k_dig_totala4_hpi},
    ContentFile{"Data/3.zrb", k_src_Data_3_ZRB, 9596608, k_dig_Data_3_ZRB},
    ContentFile{"Data/4.zrb", k_src_Data_4_ZRB, 17387220, k_dig_Data_4_ZRB},
};

constexpr ContentFile k_files_core_contingency[]{
    ContentFile{"ccdata.ccx", k_src_ccdata_ccx, 25871597, k_dig_ccdata_ccx},
    ContentFile{"ccmaps.ccx", k_src_ccmaps_ccx, 153714300, k_dig_ccmaps_ccx},
    ContentFile{"ccmiss.ccx", k_src_ccmiss_ccx, 117424509, k_dig_ccmiss_ccx},
};

constexpr ContentFile k_files_battle_tactics[]{
    ContentFile{"btdata.ccx", k_src_btdata_ccx, 23248392, k_dig_btdata_ccx},
    ContentFile{"btmaps.ccx", k_src_btmaps_ccx, 9334537, k_dig_btmaps_ccx},
    ContentFile{"tactics1.hpi", k_src_tactics1_hpi, 21030743, k_dig_tactics1_hpi},
    ContentFile{"tactics2.hpi", k_src_tactics2_hpi, 28276703, k_dig_tactics2_hpi},
    ContentFile{"tactics3.hpi", k_src_tactics3_hpi, 19785419, k_dig_tactics3_hpi},
    ContentFile{"tactics4.hpi", k_src_tactics4_hpi, 7178040, k_dig_tactics4_hpi},
    ContentFile{"tactics5.hpi", k_src_tactics5_hpi, 19206504, k_dig_tactics5_hpi},
    ContentFile{"tactics6.hpi", k_src_tactics6_hpi, 33925061, k_dig_tactics6_hpi},
    ContentFile{"tactics7.hpi", k_src_tactics7_hpi, 20009286, k_dig_tactics7_hpi},
    ContentFile{"tactics8.hpi", k_src_tactics8_hpi, 12998499, k_dig_tactics8_hpi},
};

constexpr ContentFile k_files_music[]{
    ContentFile{"music/0.mp3", k_src_music_0_mp3, 2576323, k_dig_music_0_mp3},
    ContentFile{"music/1.mp3", k_src_music_1_mp3, 2849041, k_dig_music_1_mp3},
    ContentFile{"music/2.mp3", k_src_music_2_mp3, 8196829, k_dig_music_2_mp3},
    ContentFile{"music/3.mp3", k_src_music_3_mp3, 3027719, k_dig_music_3_mp3},
    ContentFile{"music/4.mp3", k_src_music_4_mp3, 6279441, k_dig_music_4_mp3},
    ContentFile{"music/5.mp3", k_src_music_5_mp3, 4867784, k_dig_music_5_mp3},
    ContentFile{"music/6.mp3", k_src_music_6_mp3, 6466478, k_dig_music_6_mp3},
    ContentFile{"music/7.mp3", k_src_music_7_mp3, 5895964, k_dig_music_7_mp3},
    ContentFile{"music/8.mp3", k_src_music_8_mp3, 5601303, k_dig_music_8_mp3},
    ContentFile{"music/9.mp3", k_src_music_9_mp3, 2576323, k_dig_music_9_mp3},
    ContentFile{"music/10.mp3", k_src_music_10_mp3, 2849041, k_dig_music_10_mp3},
    ContentFile{"music/11.mp3", k_src_music_11_mp3, 6262723, k_dig_music_11_mp3},
    ContentFile{"music/12.mp3", k_src_music_12_mp3, 5436209, k_dig_music_12_mp3},
    ContentFile{"music/13.mp3", k_src_music_13_mp3, 6062103, k_dig_music_13_mp3},
    ContentFile{"music/14.mp3", k_src_music_14_mp3, 3785270, k_dig_music_14_mp3},
    ContentFile{"music/15.mp3", k_src_music_15_mp3, 3633760, k_dig_music_15_mp3},
    ContentFile{"music/16.mp3", k_src_music_16_mp3, 4387131, k_dig_music_16_mp3},
    ContentFile{"music/17.mp3", k_src_music_17_mp3, 3112356, k_dig_music_17_mp3},
};

constexpr ContentFile k_files_developer_units[]{
    ContentFile{"afark.ufo", k_src_AFark_ufo, 29354, k_dig_AFark_ufo},
    ContentFile{"aflea.ufo", k_src_AFlea_ufo, 27388, k_dig_AFlea_ufo},
    ContentFile{"ascarab.ufo", k_src_AScarab_ufo, 33520, k_dig_AScarab_ufo},
    ContentFile{"cormabm.ufo", k_src_Cormabm_ufo, 28271, k_dig_Cormabm_ufo},
    ContentFile{"cornecro.ufo", k_src_CorNecro_ufo, 89368, k_dig_CorNecro_ufo},
    ContentFile{"corplas.ufo", k_src_corplas_ufo, 33758, k_dig_corplas_ufo},
};

constexpr ContentFile k_files_developer_tilesets[]{
    ContentFile{"worlds.hpi", k_src_worlds_hpi, 79967143, k_dig_worlds_hpi},
};

constexpr ContentFile k_files_totala_demo[]{
    ContentFile{"TADemo.hpi", k_src_TADemo_hpi, 20474804, k_dig_TADemo_hpi},
};

constexpr std::string_view k_src_by_ccx[]{"by.ccx"};
constexpr oa::base::sha256::Digest k_dig_by_ccx[]{oa::base::sha256::parse_hex(
    "075b36626e917f4ed3be56900adf8cbc49117ebd25d7e6dc18b60d75438ee7d4").value()};
constexpr std::string_view k_src_Boneyards_BYPacific_map_gwm[]{"Boneyards/BYPacific_map.gwm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_BYPacific_map_gwm[]{oa::base::sha256::parse_hex(
    "08411f077c9071ba7f7d69c067b09a04a03066edba49ecebc61a48e93e188ba7").value()};
constexpr std::string_view k_src_Boneyards_Help_Help_def[]{"Boneyards/Help/Help.def"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help_def[]{oa::base::sha256::parse_hex(
    "0fea3da685aca642aba3a617cfeb15ca170bcfa0d9b4e5fbd0d22cf0d48e98f8").value()};
constexpr std::string_view k_src_Boneyards_Help_Help112_htm[]{"Boneyards/Help/Help112.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help112_htm[]{oa::base::sha256::parse_hex(
    "ed42b3927f86913fa2ae4759fe648136b1e26b6874e85e9dee876b930aa583cd").value()};
constexpr std::string_view k_src_Boneyards_Help_Help114_htm[]{"Boneyards/Help/Help114.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help114_htm[]{oa::base::sha256::parse_hex(
    "a374dfb51b01642b98de531a042e4bda41355758b959da74ef50f9e58edf6805").value()};
constexpr std::string_view k_src_Boneyards_Help_Help115_htm[]{"Boneyards/Help/Help115.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help115_htm[]{oa::base::sha256::parse_hex(
    "a9746eb3ff81354b195b27eb0ca67cbf258deefb65ae9edfb47985e675b5096a").value()};
constexpr std::string_view k_src_Boneyards_Help_Help123_htm[]{"Boneyards/Help/Help123.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help123_htm[]{oa::base::sha256::parse_hex(
    "6be2b793a36c46684153c568a5d69a723311b235f76e6e4af7dd8f591e5a8ccb").value()};
constexpr std::string_view k_src_Boneyards_Help_Help124_htm[]{"Boneyards/Help/Help124.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help124_htm[]{oa::base::sha256::parse_hex(
    "6b64f966eb8c113148bb9e213093476b06e690891d4f8dfe55cf9488bbebc79a").value()};
constexpr std::string_view k_src_Boneyards_Help_Help125_htm[]{"Boneyards/Help/Help125.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help125_htm[]{oa::base::sha256::parse_hex(
    "1085de4dfc8c3004d35730a441d1bdada09de8db647a3b3686532f08d86ddfb7").value()};
constexpr std::string_view k_src_Boneyards_Help_Help128_htm[]{"Boneyards/Help/Help128.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help128_htm[]{oa::base::sha256::parse_hex(
    "cef393c37c59246c612b8f9554af6f22e280e1ae280c89a43fe31710b4929f25").value()};
constexpr std::string_view k_src_Boneyards_Help_Help168_htm[]{"Boneyards/Help/Help168.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help168_htm[]{oa::base::sha256::parse_hex(
    "fa2b56d85fb41fbcfdbd05103722b2378007b6a9cc13f32dcfad139bc689928a").value()};
constexpr std::string_view k_src_Boneyards_Help_Help201_htm[]{"Boneyards/Help/Help201.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help201_htm[]{oa::base::sha256::parse_hex(
    "2dbfec7af9a79843484cd0bd50e87d886bf85a5e9512cb04efcc04bbde686989").value()};
constexpr std::string_view k_src_Boneyards_Help_Help226_htm[]{"Boneyards/Help/Help226.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help226_htm[]{oa::base::sha256::parse_hex(
    "acf12e7bc199a496a6679acd2d3a39b09253f06555f2d3e5ce7e213eceb2769e").value()};
constexpr std::string_view k_src_Boneyards_Help_Help227_htm[]{"Boneyards/Help/Help227.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help227_htm[]{oa::base::sha256::parse_hex(
    "10381d25b0c9c609f1ef3575b3a7ada8b8757fe1c5b78ab11336100229b3d2f4").value()};
constexpr std::string_view k_src_Boneyards_Help_Help38_htm[]{"Boneyards/Help/Help38.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help38_htm[]{oa::base::sha256::parse_hex(
    "b32ccce93142eebee844ce05191fa2198602e3131b21c8d01cb0226bab591709").value()};
constexpr std::string_view k_src_Boneyards_Help_Help39_htm[]{"Boneyards/Help/Help39.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help39_htm[]{oa::base::sha256::parse_hex(
    "3288808277167ec6293e3f3cbcd00882fab6f2c3a7feec45b26a9ba7635d1f47").value()};
constexpr std::string_view k_src_Boneyards_Help_Help40_htm[]{"Boneyards/Help/Help40.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help40_htm[]{oa::base::sha256::parse_hex(
    "45c376861bbb4ea6bc1a9e99921db935a2f1ea6e46feeee84d10456fcb705e22").value()};
constexpr std::string_view k_src_Boneyards_Help_Help41_htm[]{"Boneyards/Help/Help41.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help41_htm[]{oa::base::sha256::parse_hex(
    "5b85cbe4b681e4312ce4ab06ee6828cccc4627de393567004ede5ef3f58f887a").value()};
constexpr std::string_view k_src_Boneyards_Help_Help42_htm[]{"Boneyards/Help/Help42.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help42_htm[]{oa::base::sha256::parse_hex(
    "61ec47427ef8bc5ce001c4569f37928ab9bf076ea52a701a669598af8dfb5028").value()};
constexpr std::string_view k_src_Boneyards_Help_Help45_htm[]{"Boneyards/Help/Help45.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help45_htm[]{oa::base::sha256::parse_hex(
    "f3f21ca855fb9d10dd8a1ce4344207387584db4a20826e7c5239218921995610").value()};
constexpr std::string_view k_src_Boneyards_Help_Help46_htm[]{"Boneyards/Help/Help46.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help46_htm[]{oa::base::sha256::parse_hex(
    "5e916fc99a4b744ba52a97a4502e3fcfe54d578aee70201bb1d208ccb2d87a58").value()};
constexpr std::string_view k_src_Boneyards_Help_Help47_htm[]{"Boneyards/Help/Help47.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help47_htm[]{oa::base::sha256::parse_hex(
    "4e8f54a69e3e70a6fd095478f29c0bf7df8d113505e7e64891dacd3e7f69233f").value()};
constexpr std::string_view k_src_Boneyards_Help_Help48_htm[]{"Boneyards/Help/Help48.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help48_htm[]{oa::base::sha256::parse_hex(
    "603a2c37043d2b2b8a4878c458f05178f1b3f25b8b2aad70d8ab96baf4f0c571").value()};
constexpr std::string_view k_src_Boneyards_Help_Help50_htm[]{"Boneyards/Help/Help50.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help50_htm[]{oa::base::sha256::parse_hex(
    "a15df5c9fd7940cf46ff06ae53d8cc92eb778516a585f32b72e488bcb6672e06").value()};
constexpr std::string_view k_src_Boneyards_Help_Help53_htm[]{"Boneyards/Help/Help53.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help53_htm[]{oa::base::sha256::parse_hex(
    "e08290d809f42ce3b8350451a114c802ec37c773af13cd05defdedcf40f63795").value()};
constexpr std::string_view k_src_Boneyards_Help_Help54_htm[]{"Boneyards/Help/Help54.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help54_htm[]{oa::base::sha256::parse_hex(
    "19beb5f5f1008993468178b713eab74bf69f1d097fc9517c9d531db60636f62e").value()};
constexpr std::string_view k_src_Boneyards_Help_Help57_htm[]{"Boneyards/Help/Help57.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help57_htm[]{oa::base::sha256::parse_hex(
    "d1bc40e6b81ff159f6cbdfa77d86709e49bd8a9c91acb69489c4cf146790a912").value()};
constexpr std::string_view k_src_Boneyards_Help_Help59_htm[]{"Boneyards/Help/Help59.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help59_htm[]{oa::base::sha256::parse_hex(
    "8ed5901b5fff971159c4c3e6e2be31e01633797376c023ce9b2d4fc26a5cca50").value()};
constexpr std::string_view k_src_Boneyards_Help_Help60_htm[]{"Boneyards/Help/Help60.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help60_htm[]{oa::base::sha256::parse_hex(
    "56d8c0d196b5cb56bee626c49098838d9cc40713b6bfc735b9c12285407fbb69").value()};
constexpr std::string_view k_src_Boneyards_Help_Help66_htm[]{"Boneyards/Help/Help66.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help66_htm[]{oa::base::sha256::parse_hex(
    "1f79e45bd58ccce8aa27b8f9888af9b8149d84fbb981c9e6a2848d519f5fa0a1").value()};
constexpr std::string_view k_src_Boneyards_Help_Help67_htm[]{"Boneyards/Help/Help67.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help67_htm[]{oa::base::sha256::parse_hex(
    "a21aea9ca55513732902c745642ae2308d7297a57c716426f482bd22b0fff352").value()};
constexpr std::string_view k_src_Boneyards_Help_Help68_htm[]{"Boneyards/Help/Help68.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help68_htm[]{oa::base::sha256::parse_hex(
    "1942ab74543ef610bf8bb16cc13c1b2a45b67c321c7474ae6f3b23c92ee0014f").value()};
constexpr std::string_view k_src_Boneyards_Help_Help69_htm[]{"Boneyards/Help/Help69.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help69_htm[]{oa::base::sha256::parse_hex(
    "53c6d2f5095aafa6c04c8d93a575848e1e81644547daf60c1e32078d812c6b8d").value()};
constexpr std::string_view k_src_Boneyards_Help_Help70_htm[]{"Boneyards/Help/Help70.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help70_htm[]{oa::base::sha256::parse_hex(
    "3e9a619757caff6c4af55c7a66e0d467733b0dd275185b71b6fb9882a118021b").value()};
constexpr std::string_view k_src_Boneyards_Help_Help71_htm[]{"Boneyards/Help/Help71.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help71_htm[]{oa::base::sha256::parse_hex(
    "1a85198369f2d94f4cd182029d9a46040b73cbfcc23206fe9828f419217bf3ce").value()};
constexpr std::string_view k_src_Boneyards_Help_Help72_htm[]{"Boneyards/Help/Help72.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help72_htm[]{oa::base::sha256::parse_hex(
    "526132a8bdc3b793891916b102b31f37e84f423b934b1a4929b18f81f4299bfd").value()};
constexpr std::string_view k_src_Boneyards_Help_Help73_htm[]{"Boneyards/Help/Help73.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help73_htm[]{oa::base::sha256::parse_hex(
    "395440d317b74b196c9636362accf3488556b59cc04dc9686021e69a82f3401e").value()};
constexpr std::string_view k_src_Boneyards_Help_Help74_htm[]{"Boneyards/Help/Help74.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help74_htm[]{oa::base::sha256::parse_hex(
    "db65eb996932be20faa93d84ca6215ce1288e55b209db6cdddd1f58f6894590e").value()};
constexpr std::string_view k_src_Boneyards_Help_Help75_htm[]{"Boneyards/Help/Help75.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Help_Help75_htm[]{oa::base::sha256::parse_hex(
    "da945c22980fcf7617bc99d51a1337ce969b409fcc4f75da95dbb8bb9c453eb8").value()};
constexpr std::string_view k_src_Boneyards_Ladders_Ladders_def[]{"Boneyards/Ladders/Ladders.def"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Ladders_Ladders_def[]{oa::base::sha256::parse_hex(
    "c1704475c0ffe901bf502c1a51220e90343ff686354bc9de0a2c907775c75518").value()};
constexpr std::string_view k_src_Boneyards_Profile_BYInfoTemplate_htm[]{"Boneyards/Profile/BYInfoTemplate.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Profile_BYInfoTemplate_htm[]{oa::base::sha256::parse_hex(
    "72e936c84ab494b882b9819c7191de3778963a0c0e60f7ac01d7f967fc637666").value()};
constexpr std::string_view k_src_Boneyards_Profile_Duel_LadderPU_htm[]{"Boneyards/Profile/Duel_LadderPU.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Profile_Duel_LadderPU_htm[]{oa::base::sha256::parse_hex(
    "e7a2f7c6167764aa248876a9caa3fc2200d0f249ea103f7ebbca6d035b901ef0").value()};
constexpr std::string_view k_src_Boneyards_Profile_GWarArm_LadderPU_htm[]{"Boneyards/Profile/GWarArm_LadderPU.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Profile_GWarArm_LadderPU_htm[]{oa::base::sha256::parse_hex(
    "acd185d09810f6ccbeb3f08ecd89181e943c9abbe6b00788bf30400dbc3c1f8f").value()};
constexpr std::string_view k_src_Boneyards_Profile_GWarCore_LadderPU_htm[]{"Boneyards/Profile/GWarCore_LadderPU.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Profile_GWarCore_LadderPU_htm[]{oa::base::sha256::parse_hex(
    "bd59962e4efadac7d962c5aadd92e9a206221fdbec5351eb60613c644a62d27f").value()};
constexpr std::string_view k_src_Boneyards_Profile_GWarTrainingArm_LadderPU_htm[]{"Boneyards/Profile/GWarTrainingArm_LadderPU.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Profile_GWarTrainingArm_LadderPU_htm[]{oa::base::sha256::parse_hex(
    "7c25a44a895cb9dabff5248f6fab932ebe36dac8324a24927d9b56f7ab78d02a").value()};
constexpr std::string_view k_src_Boneyards_Profile_GWarTrainingCore_LadderPU_htm[]{"Boneyards/Profile/GWarTrainingCore_LadderPU.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Profile_GWarTrainingCore_LadderPU_htm[]{oa::base::sha256::parse_hex(
    "103fd1844c6177137328afe9ab8d7438e0776d412f6377f5b9558b8f44219eec").value()};
constexpr std::string_view k_src_Boneyards_Profile_PopupInfoTemplate_htm[]{"Boneyards/Profile/PopupInfoTemplate.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Profile_PopupInfoTemplate_htm[]{oa::base::sha256::parse_hex(
    "d70fae6685bcb0f966e75cb34b7ffd5088f69663529d425dfa3d17dab3ac9e3e").value()};
constexpr std::string_view k_src_Boneyards_Profile_Profile_def[]{"Boneyards/Profile/Profile.def"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Profile_Profile_def[]{oa::base::sha256::parse_hex(
    "e5385f3d514d57227f6da16b1dd3cb00eb3ac3d5bcba612f757457c2d503c08a").value()};
constexpr std::string_view k_src_Boneyards_Profile_WTA_LadderPU_htm[]{"Boneyards/Profile/WTA_LadderPU.htm"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_Profile_WTA_LadderPU_htm[]{oa::base::sha256::parse_hex(
    "a24499f7ae2ebb1d826eb374f9098704a90bfb226b51b55c26deb733b101b4b3").value()};
constexpr std::string_view k_src_Boneyards_images_GameForming_png[]{"Boneyards/images/GameForming.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_GameForming_png[]{oa::base::sha256::parse_hex(
    "25d375a7928fd614e7b114662da32af3dbf60f68d1045e9bd85f8cbffde51000").value()};
constexpr std::string_view k_src_Boneyards_images_GameProgress_png[]{"Boneyards/images/GameProgress.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_GameProgress_png[]{oa::base::sha256::parse_hex(
    "5e2171ab5e5f45bbe5c9aed87270f5064a9d286594a355fe5fc27069375a1983").value()};
constexpr std::string_view k_src_Boneyards_images_I_battle_png[]{"Boneyards/images/I-battle.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_I_battle_png[]{oa::base::sha256::parse_hex(
    "cc83a4200cdae97a84c489a6f1760a20579d03617f605ec56a2f45fbedf8651f").value()};
constexpr std::string_view k_src_Boneyards_images_I_chat_png[]{"Boneyards/images/I-chat.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_I_chat_png[]{oa::base::sha256::parse_hex(
    "3876dc1040b001bb881729ba0e579cad6c73b550da8a702a865cdfc894e4f52b").value()};
constexpr std::string_view k_src_Boneyards_images_I_help_png[]{"Boneyards/images/I-help.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_I_help_png[]{oa::base::sha256::parse_hex(
    "3ddad4cecd27f1ca9b264f996b4268836e7839a0d95ecd485ff35a0a5ab254fe").value()};
constexpr std::string_view k_src_Boneyards_images_I_ladders_png[]{"Boneyards/images/I-ladders.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_I_ladders_png[]{oa::base::sha256::parse_hex(
    "36fa64e3776710a9df74242770d2a215021b6897e856ca62c4dcf3759eb0027a").value()};
constexpr std::string_view k_src_Boneyards_images_I_locator_png[]{"Boneyards/images/I-locator.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_I_locator_png[]{oa::base::sha256::parse_hex(
    "023f74a14b09990b58bd7b34ab8d1163b569d1d365078d63bee3144bcd070ae1").value()};
constexpr std::string_view k_src_Boneyards_images_I_news_png[]{"Boneyards/images/I-news.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_I_news_png[]{oa::base::sha256::parse_hex(
    "c950902358fc3927f74d63679583b37e202e214461fc288dbe34082280d1980b").value()};
constexpr std::string_view k_src_Boneyards_images_I_profile_png[]{"Boneyards/images/I-profile.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_I_profile_png[]{oa::base::sha256::parse_hex(
    "8d5ddccaa15eb364f2d7e3aac49da2ec0b4f577cfbd29abf17da8c70238f91ee").value()};
constexpr std::string_view k_src_Boneyards_images_I_quickplay_png[]{"Boneyards/images/I-quickplay.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_I_quickplay_png[]{oa::base::sha256::parse_hex(
    "45a4d50ddd2c76dc1d3f35a29152d68001ad10810eea7da26329cf2fc1949b24").value()};
constexpr std::string_view k_src_Boneyards_images_I_recon_png[]{"Boneyards/images/I-recon.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_I_recon_png[]{oa::base::sha256::parse_hex(
    "378a47d1cfa824f55ec86d56ec6952967a717c7795f736b575efa20f49c982bd").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_ARM0_png[]{"Boneyards/images/RANK_ARM0.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_ARM0_png[]{oa::base::sha256::parse_hex(
    "6b095f90b0841981a73383053e1bcb55c4d9eb588504df5aa50cdd219faa084a").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_ARM1_png[]{"Boneyards/images/RANK_ARM1.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_ARM1_png[]{oa::base::sha256::parse_hex(
    "2eebb0fb8f86277cdda70e27900533138bf7c49269e496900cc6c1aabb850480").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_ARM2_png[]{"Boneyards/images/RANK_ARM2.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_ARM2_png[]{oa::base::sha256::parse_hex(
    "acf9005b5aad93b7289996d99764eb6bcaa948ada1d460e6a51f662cf7f9cc84").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_ARM3_png[]{"Boneyards/images/RANK_ARM3.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_ARM3_png[]{oa::base::sha256::parse_hex(
    "6fc3f2c809324dfe432c65ba05faf88fb485437ba86a51565312db2cef7cfd82").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_ARM4_png[]{"Boneyards/images/RANK_ARM4.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_ARM4_png[]{oa::base::sha256::parse_hex(
    "39e96b4f7ceb2d74075b66d9432cdd2597a152f6e8246bc989ea0fac5681aa06").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_ARM5_png[]{"Boneyards/images/RANK_ARM5.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_ARM5_png[]{oa::base::sha256::parse_hex(
    "8459eeb30f75dae19ddf37e0c547582ccbbfa28fe5045194038a4daf9ed9ad91").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_ARM6_png[]{"Boneyards/images/RANK_ARM6.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_ARM6_png[]{oa::base::sha256::parse_hex(
    "8d32c6180cf922b652a73b883c782c9078886235de4f6c355d656c162244e037").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_ARM7_png[]{"Boneyards/images/RANK_ARM7.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_ARM7_png[]{oa::base::sha256::parse_hex(
    "a427243ec8bcc16232da2c37f05e109d6583519c1cb9ba98a1ce6f229ccc7e29").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_ARM8_png[]{"Boneyards/images/RANK_ARM8.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_ARM8_png[]{oa::base::sha256::parse_hex(
    "42aa35728f74bc9670cec6cd52d4dd073678ce33cfa226cfb91f1acf73e0bd25").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_CORE0_png[]{"Boneyards/images/RANK_CORE0.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_CORE0_png[]{oa::base::sha256::parse_hex(
    "8697814a9a9417ca2403fdd0b965a001ef8d82ed6bbb060c69ada808a2dab767").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_CORE1_png[]{"Boneyards/images/RANK_CORE1.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_CORE1_png[]{oa::base::sha256::parse_hex(
    "75055e695b734537d6c7ac8a3f611c29a8dbc0691b4ba36d77a9dbf1aa33b45e").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_CORE2_png[]{"Boneyards/images/RANK_CORE2.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_CORE2_png[]{oa::base::sha256::parse_hex(
    "d17d06939c3a675e53c8f6c19ada0b6dfd7b7e7c63a05ac70f20478039f04733").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_CORE3_png[]{"Boneyards/images/RANK_CORE3.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_CORE3_png[]{oa::base::sha256::parse_hex(
    "eedc5cb3724b3f6228255735fdc591fe3eb0e5febef04786518942fd3c5d3747").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_CORE4_png[]{"Boneyards/images/RANK_CORE4.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_CORE4_png[]{oa::base::sha256::parse_hex(
    "e292752c596c8a9ac9cfc08c6d5d5ebca2bc27eea180ff6b20a401274b5d5ed7").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_CORE5_png[]{"Boneyards/images/RANK_CORE5.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_CORE5_png[]{oa::base::sha256::parse_hex(
    "dae600c50148eafdc96cca08dd94980c2027c789c4ef1badb66984bf8cbd45f6").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_CORE6_png[]{"Boneyards/images/RANK_CORE6.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_CORE6_png[]{oa::base::sha256::parse_hex(
    "712e1699aee251b14df6643230e4e584cba7446b7a496739c7799c4741871049").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_CORE7_png[]{"Boneyards/images/RANK_CORE7.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_CORE7_png[]{oa::base::sha256::parse_hex(
    "883cfc0e2256b5a16e8c7261050319d9d993d4e3a967db3d96e58b86ea9b1b42").value()};
constexpr std::string_view k_src_Boneyards_images_RANK_CORE8_png[]{"Boneyards/images/RANK_CORE8.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_RANK_CORE8_png[]{oa::base::sha256::parse_hex(
    "77bc4d42a361c09f776b612dbdf80eb3b683a88af217af93d0019541938f75f8").value()};
constexpr std::string_view k_src_Boneyards_images_amen_logo_png[]{"Boneyards/images/amen_logo.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_amen_logo_png[]{oa::base::sha256::parse_hex(
    "b7cd396b9e0d53ed1909545e5ae7697747540b0a11a4a805360c7675efa43596").value()};
constexpr std::string_view k_src_Boneyards_images_anon_png[]{"Boneyards/images/anon.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_anon_png[]{oa::base::sha256::parse_hex(
    "c91934702b651cecc73151eb84243d07d718d60ebdac64f8396cb66a7ead9e93").value()};
constexpr std::string_view k_src_Boneyards_images_battles_png[]{"Boneyards/images/battles.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_battles_png[]{oa::base::sha256::parse_hex(
    "49169bad40edfc1332eb26474bb13fde6e1acc1055b417ca3d200f8cca159c55").value()};
constexpr std::string_view k_src_Boneyards_images_chat_png[]{"Boneyards/images/chat.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_chat_png[]{oa::base::sha256::parse_hex(
    "981f0a80ea56dac40e7ce5760d1c387f0b3cdb745005e7320d8c354d489c0b78").value()};
constexpr std::string_view k_src_Boneyards_images_help_png[]{"Boneyards/images/help.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_help_png[]{oa::base::sha256::parse_hex(
    "228531ddd7b57488abebf4475e79de47be82fdc708e7b85b7637307d3b662620").value()};
constexpr std::string_view k_src_Boneyards_images_king_logo_png[]{"Boneyards/images/king_logo.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_king_logo_png[]{oa::base::sha256::parse_hex(
    "3584fb4ea077f03989e7bb27d9c47d8a7a8558f2d8b68afb71eb75d9e0143e53").value()};
constexpr std::string_view k_src_Boneyards_images_ladder_png[]{"Boneyards/images/ladder.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_ladder_png[]{oa::base::sha256::parse_hex(
    "34df4f5fc0ec0289dbaba92f78805d3e9db19f6790e82eb200c2783c1316700d").value()};
constexpr std::string_view k_src_Boneyards_images_latBad_png[]{"Boneyards/images/latBad.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_latBad_png[]{oa::base::sha256::parse_hex(
    "4abf24cdd68addf83d8fadbf1095021d6638925ebc3288f03b96d633e779516d").value()};
constexpr std::string_view k_src_Boneyards_images_latGood_png[]{"Boneyards/images/latGood.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_latGood_png[]{oa::base::sha256::parse_hex(
    "6df9344510eb18a4b2892575a33dd4db53cb481333a06091222a9fa6b4c7bbd5").value()};
constexpr std::string_view k_src_Boneyards_images_latOK_png[]{"Boneyards/images/latOK.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_latOK_png[]{oa::base::sha256::parse_hex(
    "7de9419f3e239a4f82290246405748e696e6a64f4126a9467ba471da7d8284e5").value()};
constexpr std::string_view k_src_Boneyards_images_locator_png[]{"Boneyards/images/locator.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_locator_png[]{oa::base::sha256::parse_hex(
    "601f9fd5a3802b9bc5eda3024f5c92d1f86e205812f3702a148a2c203ec39a09").value()};
constexpr std::string_view k_src_Boneyards_images_login_png[]{"Boneyards/images/login.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_login_png[]{oa::base::sha256::parse_hex(
    "56be82667315d96e70387fc46a8bb40ca09e57d62bacba378aba5d2036305826").value()};
constexpr std::string_view k_src_Boneyards_images_map_png[]{"Boneyards/images/map.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_map_png[]{oa::base::sha256::parse_hex(
    "ab3db12edbf11d851a9879428457c57f8858d0392c125c758ec2913eed7d8a7e").value()};
constexpr std::string_view k_src_Boneyards_images_news_png[]{"Boneyards/images/news.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_news_png[]{oa::base::sha256::parse_hex(
    "a18a9f37ea0535c72f8bd733dcaa3076bc38dd8a6d9522dd7f4ab8d18af826fe").value()};
constexpr std::string_view k_src_Boneyards_images_profile_png[]{"Boneyards/images/profile.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_profile_png[]{oa::base::sha256::parse_hex(
    "966e4e9a1823350acc330af1b4054f82ffeb366089d1bf7a0b107e0a3b0122e6").value()};
constexpr std::string_view k_src_Boneyards_images_r1_png[]{"Boneyards/images/r1.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_r1_png[]{oa::base::sha256::parse_hex(
    "42aa35728f74bc9670cec6cd52d4dd073678ce33cfa226cfb91f1acf73e0bd25").value()};
constexpr std::string_view k_src_Boneyards_images_r2_png[]{"Boneyards/images/r2.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_r2_png[]{oa::base::sha256::parse_hex(
    "a427243ec8bcc16232da2c37f05e109d6583519c1cb9ba98a1ce6f229ccc7e29").value()};
constexpr std::string_view k_src_Boneyards_images_r3_png[]{"Boneyards/images/r3.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_r3_png[]{oa::base::sha256::parse_hex(
    "8d32c6180cf922b652a73b883c782c9078886235de4f6c355d656c162244e037").value()};
constexpr std::string_view k_src_Boneyards_images_r4_png[]{"Boneyards/images/r4.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_r4_png[]{oa::base::sha256::parse_hex(
    "8459eeb30f75dae19ddf37e0c547582ccbbfa28fe5045194038a4daf9ed9ad91").value()};
constexpr std::string_view k_src_Boneyards_images_r5_png[]{"Boneyards/images/r5.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_r5_png[]{oa::base::sha256::parse_hex(
    "39e96b4f7ceb2d74075b66d9432cdd2597a152f6e8246bc989ea0fac5681aa06").value()};
constexpr std::string_view k_src_Boneyards_images_r6_png[]{"Boneyards/images/r6.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_r6_png[]{oa::base::sha256::parse_hex(
    "6fc3f2c809324dfe432c65ba05faf88fb485437ba86a51565312db2cef7cfd82").value()};
constexpr std::string_view k_src_Boneyards_images_r7_png[]{"Boneyards/images/r7.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_r7_png[]{oa::base::sha256::parse_hex(
    "acf9005b5aad93b7289996d99764eb6bcaa948ada1d460e6a51f662cf7f9cc84").value()};
constexpr std::string_view k_src_Boneyards_images_r8_png[]{"Boneyards/images/r8.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_r8_png[]{oa::base::sha256::parse_hex(
    "2eebb0fb8f86277cdda70e27900533138bf7c49269e496900cc6c1aabb850480").value()};
constexpr std::string_view k_src_Boneyards_images_r9_png[]{"Boneyards/images/r9.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_r9_png[]{oa::base::sha256::parse_hex(
    "6b095f90b0841981a73383053e1bcb55c4d9eb588504df5aa50cdd219faa084a").value()};
constexpr std::string_view k_src_Boneyards_images_recon_png[]{"Boneyards/images/recon.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_recon_png[]{oa::base::sha256::parse_hex(
    "6ecf7d7809ef7d55c23ba9d1d8197ed2b3c56d60deebcf2a3975d1183135774d").value()};
constexpr std::string_view k_src_Boneyards_images_reg_png[]{"Boneyards/images/reg.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_reg_png[]{oa::base::sha256::parse_hex(
    "2610f8ac259b8314e443a417827a310037fb09757dc4f42bbf5380ed93600e3f").value()};
constexpr std::string_view k_src_Boneyards_images_s_tabtbadge_png[]{"Boneyards/images/s-tabtbadge.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_s_tabtbadge_png[]{oa::base::sha256::parse_hex(
    "3a16d51b6f2c265a999ad0c2391f5d266241189bab94174bf87f70260652167c").value()};
constexpr std::string_view k_src_Boneyards_images_s_taccbadge_png[]{"Boneyards/images/s-taccbadge.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_s_taccbadge_png[]{oa::base::sha256::parse_hex(
    "0bba7b9a903e90cc380b735b9890555123ca282bfc97d2050c16bf973e070140").value()};
constexpr std::string_view k_src_Boneyards_images_sysop_png[]{"Boneyards/images/sysop.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_sysop_png[]{oa::base::sha256::parse_hex(
    "b6c61bc325607f8fb47b143637754ac37e74a5a5441aa8fe6ebdb6957a7cd7a9").value()};
constexpr std::string_view k_src_Boneyards_images_tacommpack_png[]{"Boneyards/images/tacommpack.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_tacommpack_png[]{oa::base::sha256::parse_hex(
    "b5c94165d366cd1e21484bd43c206765ff22d8e30ec409be66a0011269b93ff9").value()};
constexpr std::string_view k_src_Boneyards_images_update_png[]{"Boneyards/images/update.png"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_images_update_png[]{oa::base::sha256::parse_hex(
    "5d55d3d7e28ca2b178c5d6c07f0b6f985a0a521e8dd3cf1bebbb822323f8fce1").value()};
constexpr std::string_view k_src_Boneyards_server_byd[]{"Boneyards/server.byd"};
constexpr oa::base::sha256::Digest k_dig_Boneyards_server_byd[]{oa::base::sha256::parse_hex(
    "cb8fa443baa72625b0e30775f7962a32831731992b5f334a6c24db5be561d25a").value()};
constexpr ContentFile k_files_boneyards[]{
    ContentFile{"by.ccx", k_src_by_ccx, 1199000, k_dig_by_ccx},
    ContentFile{"Boneyards/BYPacific_map.gwm", k_src_Boneyards_BYPacific_map_gwm, 17231, k_dig_Boneyards_BYPacific_map_gwm},
    ContentFile{"Boneyards/Help/Help.def", k_src_Boneyards_Help_Help_def, 3831, k_dig_Boneyards_Help_Help_def},
    ContentFile{"Boneyards/Help/Help112.htm", k_src_Boneyards_Help_Help112_htm, 986, k_dig_Boneyards_Help_Help112_htm},
    ContentFile{"Boneyards/Help/Help114.htm", k_src_Boneyards_Help_Help114_htm, 819, k_dig_Boneyards_Help_Help114_htm},
    ContentFile{"Boneyards/Help/Help115.htm", k_src_Boneyards_Help_Help115_htm, 424, k_dig_Boneyards_Help_Help115_htm},
    ContentFile{"Boneyards/Help/Help123.htm", k_src_Boneyards_Help_Help123_htm, 3526, k_dig_Boneyards_Help_Help123_htm},
    ContentFile{"Boneyards/Help/Help124.htm", k_src_Boneyards_Help_Help124_htm, 831, k_dig_Boneyards_Help_Help124_htm},
    ContentFile{"Boneyards/Help/Help125.htm", k_src_Boneyards_Help_Help125_htm, 783, k_dig_Boneyards_Help_Help125_htm},
    ContentFile{"Boneyards/Help/Help128.htm", k_src_Boneyards_Help_Help128_htm, 964, k_dig_Boneyards_Help_Help128_htm},
    ContentFile{"Boneyards/Help/Help168.htm", k_src_Boneyards_Help_Help168_htm, 664, k_dig_Boneyards_Help_Help168_htm},
    ContentFile{"Boneyards/Help/Help201.htm", k_src_Boneyards_Help_Help201_htm, 2358, k_dig_Boneyards_Help_Help201_htm},
    ContentFile{"Boneyards/Help/Help226.htm", k_src_Boneyards_Help_Help226_htm, 565, k_dig_Boneyards_Help_Help226_htm},
    ContentFile{"Boneyards/Help/Help227.htm", k_src_Boneyards_Help_Help227_htm, 697, k_dig_Boneyards_Help_Help227_htm},
    ContentFile{"Boneyards/Help/Help38.htm", k_src_Boneyards_Help_Help38_htm, 3329, k_dig_Boneyards_Help_Help38_htm},
    ContentFile{"Boneyards/Help/Help39.htm", k_src_Boneyards_Help_Help39_htm, 222, k_dig_Boneyards_Help_Help39_htm},
    ContentFile{"Boneyards/Help/Help40.htm", k_src_Boneyards_Help_Help40_htm, 961, k_dig_Boneyards_Help_Help40_htm},
    ContentFile{"Boneyards/Help/Help41.htm", k_src_Boneyards_Help_Help41_htm, 3429, k_dig_Boneyards_Help_Help41_htm},
    ContentFile{"Boneyards/Help/Help42.htm", k_src_Boneyards_Help_Help42_htm, 3594, k_dig_Boneyards_Help_Help42_htm},
    ContentFile{"Boneyards/Help/Help45.htm", k_src_Boneyards_Help_Help45_htm, 785, k_dig_Boneyards_Help_Help45_htm},
    ContentFile{"Boneyards/Help/Help46.htm", k_src_Boneyards_Help_Help46_htm, 1809, k_dig_Boneyards_Help_Help46_htm},
    ContentFile{"Boneyards/Help/Help47.htm", k_src_Boneyards_Help_Help47_htm, 2246, k_dig_Boneyards_Help_Help47_htm},
    ContentFile{"Boneyards/Help/Help48.htm", k_src_Boneyards_Help_Help48_htm, 4759, k_dig_Boneyards_Help_Help48_htm},
    ContentFile{"Boneyards/Help/Help50.htm", k_src_Boneyards_Help_Help50_htm, 941, k_dig_Boneyards_Help_Help50_htm},
    ContentFile{"Boneyards/Help/Help53.htm", k_src_Boneyards_Help_Help53_htm, 1270, k_dig_Boneyards_Help_Help53_htm},
    ContentFile{"Boneyards/Help/Help54.htm", k_src_Boneyards_Help_Help54_htm, 842, k_dig_Boneyards_Help_Help54_htm},
    ContentFile{"Boneyards/Help/Help57.htm", k_src_Boneyards_Help_Help57_htm, 933, k_dig_Boneyards_Help_Help57_htm},
    ContentFile{"Boneyards/Help/Help59.htm", k_src_Boneyards_Help_Help59_htm, 922, k_dig_Boneyards_Help_Help59_htm},
    ContentFile{"Boneyards/Help/Help60.htm", k_src_Boneyards_Help_Help60_htm, 2108, k_dig_Boneyards_Help_Help60_htm},
    ContentFile{"Boneyards/Help/Help66.htm", k_src_Boneyards_Help_Help66_htm, 1043, k_dig_Boneyards_Help_Help66_htm},
    ContentFile{"Boneyards/Help/Help67.htm", k_src_Boneyards_Help_Help67_htm, 1170, k_dig_Boneyards_Help_Help67_htm},
    ContentFile{"Boneyards/Help/Help68.htm", k_src_Boneyards_Help_Help68_htm, 1442, k_dig_Boneyards_Help_Help68_htm},
    ContentFile{"Boneyards/Help/Help69.htm", k_src_Boneyards_Help_Help69_htm, 1186, k_dig_Boneyards_Help_Help69_htm},
    ContentFile{"Boneyards/Help/Help70.htm", k_src_Boneyards_Help_Help70_htm, 1149, k_dig_Boneyards_Help_Help70_htm},
    ContentFile{"Boneyards/Help/Help71.htm", k_src_Boneyards_Help_Help71_htm, 1959, k_dig_Boneyards_Help_Help71_htm},
    ContentFile{"Boneyards/Help/Help72.htm", k_src_Boneyards_Help_Help72_htm, 2112, k_dig_Boneyards_Help_Help72_htm},
    ContentFile{"Boneyards/Help/Help73.htm", k_src_Boneyards_Help_Help73_htm, 2298, k_dig_Boneyards_Help_Help73_htm},
    ContentFile{"Boneyards/Help/Help74.htm", k_src_Boneyards_Help_Help74_htm, 2550, k_dig_Boneyards_Help_Help74_htm},
    ContentFile{"Boneyards/Help/Help75.htm", k_src_Boneyards_Help_Help75_htm, 1981, k_dig_Boneyards_Help_Help75_htm},
    ContentFile{"Boneyards/Ladders/Ladders.def", k_src_Boneyards_Ladders_Ladders_def, 1147, k_dig_Boneyards_Ladders_Ladders_def},
    ContentFile{"Boneyards/Profile/BYInfoTemplate.htm", k_src_Boneyards_Profile_BYInfoTemplate_htm, 320, k_dig_Boneyards_Profile_BYInfoTemplate_htm},
    ContentFile{"Boneyards/Profile/Duel_LadderPU.htm", k_src_Boneyards_Profile_Duel_LadderPU_htm, 693, k_dig_Boneyards_Profile_Duel_LadderPU_htm},
    ContentFile{"Boneyards/Profile/GWarArm_LadderPU.htm", k_src_Boneyards_Profile_GWarArm_LadderPU_htm, 1697, k_dig_Boneyards_Profile_GWarArm_LadderPU_htm},
    ContentFile{"Boneyards/Profile/GWarCore_LadderPU.htm", k_src_Boneyards_Profile_GWarCore_LadderPU_htm, 1700, k_dig_Boneyards_Profile_GWarCore_LadderPU_htm},
    ContentFile{"Boneyards/Profile/GWarTrainingArm_LadderPU.htm", k_src_Boneyards_Profile_GWarTrainingArm_LadderPU_htm, 382, k_dig_Boneyards_Profile_GWarTrainingArm_LadderPU_htm},
    ContentFile{"Boneyards/Profile/GWarTrainingCore_LadderPU.htm", k_src_Boneyards_Profile_GWarTrainingCore_LadderPU_htm, 383, k_dig_Boneyards_Profile_GWarTrainingCore_LadderPU_htm},
    ContentFile{"Boneyards/Profile/PopupInfoTemplate.htm", k_src_Boneyards_Profile_PopupInfoTemplate_htm, 1109, k_dig_Boneyards_Profile_PopupInfoTemplate_htm},
    ContentFile{"Boneyards/Profile/Profile.def", k_src_Boneyards_Profile_Profile_def, 1581, k_dig_Boneyards_Profile_Profile_def},
    ContentFile{"Boneyards/Profile/WTA_LadderPU.htm", k_src_Boneyards_Profile_WTA_LadderPU_htm, 632, k_dig_Boneyards_Profile_WTA_LadderPU_htm},
    ContentFile{"Boneyards/images/GameForming.png", k_src_Boneyards_images_GameForming_png, 988, k_dig_Boneyards_images_GameForming_png},
    ContentFile{"Boneyards/images/GameProgress.png", k_src_Boneyards_images_GameProgress_png, 993, k_dig_Boneyards_images_GameProgress_png},
    ContentFile{"Boneyards/images/I-battle.png", k_src_Boneyards_images_I_battle_png, 1826, k_dig_Boneyards_images_I_battle_png},
    ContentFile{"Boneyards/images/I-chat.png", k_src_Boneyards_images_I_chat_png, 1844, k_dig_Boneyards_images_I_chat_png},
    ContentFile{"Boneyards/images/I-help.png", k_src_Boneyards_images_I_help_png, 1805, k_dig_Boneyards_images_I_help_png},
    ContentFile{"Boneyards/images/I-ladders.png", k_src_Boneyards_images_I_ladders_png, 1859, k_dig_Boneyards_images_I_ladders_png},
    ContentFile{"Boneyards/images/I-locator.png", k_src_Boneyards_images_I_locator_png, 1850, k_dig_Boneyards_images_I_locator_png},
    ContentFile{"Boneyards/images/I-news.png", k_src_Boneyards_images_I_news_png, 1880, k_dig_Boneyards_images_I_news_png},
    ContentFile{"Boneyards/images/I-profile.png", k_src_Boneyards_images_I_profile_png, 1816, k_dig_Boneyards_images_I_profile_png},
    ContentFile{"Boneyards/images/I-quickplay.png", k_src_Boneyards_images_I_quickplay_png, 1677, k_dig_Boneyards_images_I_quickplay_png},
    ContentFile{"Boneyards/images/I-recon.png", k_src_Boneyards_images_I_recon_png, 1786, k_dig_Boneyards_images_I_recon_png},
    ContentFile{"Boneyards/images/RANK_ARM0.png", k_src_Boneyards_images_RANK_ARM0_png, 998, k_dig_Boneyards_images_RANK_ARM0_png},
    ContentFile{"Boneyards/images/RANK_ARM1.png", k_src_Boneyards_images_RANK_ARM1_png, 996, k_dig_Boneyards_images_RANK_ARM1_png},
    ContentFile{"Boneyards/images/RANK_ARM2.png", k_src_Boneyards_images_RANK_ARM2_png, 1001, k_dig_Boneyards_images_RANK_ARM2_png},
    ContentFile{"Boneyards/images/RANK_ARM3.png", k_src_Boneyards_images_RANK_ARM3_png, 997, k_dig_Boneyards_images_RANK_ARM3_png},
    ContentFile{"Boneyards/images/RANK_ARM4.png", k_src_Boneyards_images_RANK_ARM4_png, 988, k_dig_Boneyards_images_RANK_ARM4_png},
    ContentFile{"Boneyards/images/RANK_ARM5.png", k_src_Boneyards_images_RANK_ARM5_png, 983, k_dig_Boneyards_images_RANK_ARM5_png},
    ContentFile{"Boneyards/images/RANK_ARM6.png", k_src_Boneyards_images_RANK_ARM6_png, 979, k_dig_Boneyards_images_RANK_ARM6_png},
    ContentFile{"Boneyards/images/RANK_ARM7.png", k_src_Boneyards_images_RANK_ARM7_png, 980, k_dig_Boneyards_images_RANK_ARM7_png},
    ContentFile{"Boneyards/images/RANK_ARM8.png", k_src_Boneyards_images_RANK_ARM8_png, 976, k_dig_Boneyards_images_RANK_ARM8_png},
    ContentFile{"Boneyards/images/RANK_CORE0.png", k_src_Boneyards_images_RANK_CORE0_png, 998, k_dig_Boneyards_images_RANK_CORE0_png},
    ContentFile{"Boneyards/images/RANK_CORE1.png", k_src_Boneyards_images_RANK_CORE1_png, 996, k_dig_Boneyards_images_RANK_CORE1_png},
    ContentFile{"Boneyards/images/RANK_CORE2.png", k_src_Boneyards_images_RANK_CORE2_png, 1001, k_dig_Boneyards_images_RANK_CORE2_png},
    ContentFile{"Boneyards/images/RANK_CORE3.png", k_src_Boneyards_images_RANK_CORE3_png, 997, k_dig_Boneyards_images_RANK_CORE3_png},
    ContentFile{"Boneyards/images/RANK_CORE4.png", k_src_Boneyards_images_RANK_CORE4_png, 988, k_dig_Boneyards_images_RANK_CORE4_png},
    ContentFile{"Boneyards/images/RANK_CORE5.png", k_src_Boneyards_images_RANK_CORE5_png, 983, k_dig_Boneyards_images_RANK_CORE5_png},
    ContentFile{"Boneyards/images/RANK_CORE6.png", k_src_Boneyards_images_RANK_CORE6_png, 979, k_dig_Boneyards_images_RANK_CORE6_png},
    ContentFile{"Boneyards/images/RANK_CORE7.png", k_src_Boneyards_images_RANK_CORE7_png, 980, k_dig_Boneyards_images_RANK_CORE7_png},
    ContentFile{"Boneyards/images/RANK_CORE8.png", k_src_Boneyards_images_RANK_CORE8_png, 976, k_dig_Boneyards_images_RANK_CORE8_png},
    ContentFile{"Boneyards/images/amen_logo.png", k_src_Boneyards_images_amen_logo_png, 2358, k_dig_Boneyards_images_amen_logo_png},
    ContentFile{"Boneyards/images/anon.png", k_src_Boneyards_images_anon_png, 983, k_dig_Boneyards_images_anon_png},
    ContentFile{"Boneyards/images/battles.png", k_src_Boneyards_images_battles_png, 18086, k_dig_Boneyards_images_battles_png},
    ContentFile{"Boneyards/images/chat.png", k_src_Boneyards_images_chat_png, 19313, k_dig_Boneyards_images_chat_png},
    ContentFile{"Boneyards/images/help.png", k_src_Boneyards_images_help_png, 22947, k_dig_Boneyards_images_help_png},
    ContentFile{"Boneyards/images/king_logo.png", k_src_Boneyards_images_king_logo_png, 5086, k_dig_Boneyards_images_king_logo_png},
    ContentFile{"Boneyards/images/ladder.png", k_src_Boneyards_images_ladder_png, 19647, k_dig_Boneyards_images_ladder_png},
    ContentFile{"Boneyards/images/latBad.png", k_src_Boneyards_images_latBad_png, 958, k_dig_Boneyards_images_latBad_png},
    ContentFile{"Boneyards/images/latGood.png", k_src_Boneyards_images_latGood_png, 958, k_dig_Boneyards_images_latGood_png},
    ContentFile{"Boneyards/images/latOK.png", k_src_Boneyards_images_latOK_png, 958, k_dig_Boneyards_images_latOK_png},
    ContentFile{"Boneyards/images/locator.png", k_src_Boneyards_images_locator_png, 23814, k_dig_Boneyards_images_locator_png},
    ContentFile{"Boneyards/images/login.png", k_src_Boneyards_images_login_png, 22558, k_dig_Boneyards_images_login_png},
    ContentFile{"Boneyards/images/map.png", k_src_Boneyards_images_map_png, 23882, k_dig_Boneyards_images_map_png},
    ContentFile{"Boneyards/images/news.png", k_src_Boneyards_images_news_png, 19811, k_dig_Boneyards_images_news_png},
    ContentFile{"Boneyards/images/profile.png", k_src_Boneyards_images_profile_png, 23641, k_dig_Boneyards_images_profile_png},
    ContentFile{"Boneyards/images/r1.png", k_src_Boneyards_images_r1_png, 976, k_dig_Boneyards_images_r1_png},
    ContentFile{"Boneyards/images/r2.png", k_src_Boneyards_images_r2_png, 980, k_dig_Boneyards_images_r2_png},
    ContentFile{"Boneyards/images/r3.png", k_src_Boneyards_images_r3_png, 979, k_dig_Boneyards_images_r3_png},
    ContentFile{"Boneyards/images/r4.png", k_src_Boneyards_images_r4_png, 983, k_dig_Boneyards_images_r4_png},
    ContentFile{"Boneyards/images/r5.png", k_src_Boneyards_images_r5_png, 988, k_dig_Boneyards_images_r5_png},
    ContentFile{"Boneyards/images/r6.png", k_src_Boneyards_images_r6_png, 997, k_dig_Boneyards_images_r6_png},
    ContentFile{"Boneyards/images/r7.png", k_src_Boneyards_images_r7_png, 1001, k_dig_Boneyards_images_r7_png},
    ContentFile{"Boneyards/images/r8.png", k_src_Boneyards_images_r8_png, 996, k_dig_Boneyards_images_r8_png},
    ContentFile{"Boneyards/images/r9.png", k_src_Boneyards_images_r9_png, 998, k_dig_Boneyards_images_r9_png},
    ContentFile{"Boneyards/images/recon.png", k_src_Boneyards_images_recon_png, 24508, k_dig_Boneyards_images_recon_png},
    ContentFile{"Boneyards/images/reg.png", k_src_Boneyards_images_reg_png, 969, k_dig_Boneyards_images_reg_png},
    ContentFile{"Boneyards/images/s-tabtbadge.png", k_src_Boneyards_images_s_tabtbadge_png, 7706, k_dig_Boneyards_images_s_tabtbadge_png},
    ContentFile{"Boneyards/images/s-taccbadge.png", k_src_Boneyards_images_s_taccbadge_png, 8597, k_dig_Boneyards_images_s_taccbadge_png},
    ContentFile{"Boneyards/images/sysop.png", k_src_Boneyards_images_sysop_png, 1002, k_dig_Boneyards_images_sysop_png},
    ContentFile{"Boneyards/images/tacommpack.png", k_src_Boneyards_images_tacommpack_png, 7423, k_dig_Boneyards_images_tacommpack_png},
    ContentFile{"Boneyards/images/update.png", k_src_Boneyards_images_update_png, 24413, k_dig_Boneyards_images_update_png},
    ContentFile{"Boneyards/server.byd", k_src_Boneyards_server_byd, 46, k_dig_Boneyards_server_byd},
};

#include "kingdoms_files.inc"

// Kingdoms supplies its own console. The package carries a version line
// ("1" or "2" followed by LF), checked like every other expansion file, and
// the list of servers, which the package may change without a new engine.
constexpr std::string_view k_version_names[]{"Boneyards/version.txt"};
constexpr oa::base::sha256::Digest k_version_hashes[]{
    oa::base::sha256::parse_hex("4355a46b19d348dc2f57c046f8ef63d4538ebb936000f3c9ee954a27460dd865").value(),
    oa::base::sha256::parse_hex("53c234e5e8472b6ac51c1ae1cab3fe06fad053beb8ebfd8977b010655bfdd3c3").value(),
};
constexpr std::string_view k_server_list_names[]{"Boneyards/server.byd"};
constexpr uint64_t k_most_server_list_bytes = 4096;
constexpr ContentFile k_files_kingdoms_boneyards[]{
    ContentFile{k_version_names[0], k_version_names, 2, k_version_hashes},
    ContentFile{k_server_list_names[0], k_server_list_names, k_most_server_list_bytes, {}, true},
};

constexpr std::string_view k_extends_campaign[]{"totala"};
constexpr std::string_view k_extends_core_contingency[]{"totala"};
constexpr std::string_view k_needs_core_contingency[]{"campaign"};
constexpr std::string_view k_extends_battle_tactics[]{"totala"};
constexpr std::string_view k_needs_battle_tactics[]{"campaign"};
constexpr std::string_view k_extends_music[]{"totala"};
constexpr std::string_view k_extends_developer_units[]{"totala"};
constexpr std::string_view k_needs_developer_units[]{"core-contingency"};
constexpr std::string_view k_extends_developer_tilesets[]{"totala"};
constexpr std::string_view k_extends_boneyards[]{"totala"};
constexpr std::string_view k_extends_kingdoms[]{oa::platform::kingdoms().id};

constexpr Bundle k_bundles[]{
    Bundle{"totala", "Total Annihilation 3.1c", Kind::base_game, {}, {}, k_files_totala},
    Bundle{oa::platform::total_annihilation().demo_bundle_id, "Total Annihilation demo",
           Kind::base_game, {}, {}, k_files_totala_demo},
    Bundle{"campaign", "Campaign", Kind::expansion, k_extends_campaign, {}, k_files_campaign},
    Bundle{"core-contingency", "Core Contingency", Kind::expansion, k_extends_core_contingency, k_needs_core_contingency, k_files_core_contingency},
    Bundle{"battle-tactics", "Battle Tactics", Kind::expansion, k_extends_battle_tactics, k_needs_battle_tactics, k_files_battle_tactics},
    Bundle{"music", "Music", Kind::expansion, k_extends_music, {}, k_files_music},
    Bundle{oa::formats::content_needs::developer_units_id, "Units from the developer", Kind::expansion, k_extends_developer_units, k_needs_developer_units, k_files_developer_units},
    Bundle{oa::formats::content_needs::developer_tilesets_id, "Tilesets from the developer", Kind::expansion, k_extends_developer_tilesets, {}, k_files_developer_tilesets},
    Bundle{"boneyards", "The Boneyards", Kind::expansion, k_extends_boneyards, {}, k_files_boneyards},
    Bundle{oa::platform::kingdoms().id, oa::platform::kingdoms().name, Kind::base_game, {}, {},
           k_files_kingdoms},
    Bundle{oa::platform::kingdoms().expansions[0].id, oa::platform::kingdoms().expansions[0].name,
           Kind::expansion, k_extends_kingdoms, {}, k_files_iron_plague},
    Bundle{oa::platform::kingdoms().demo_bundle_id, oa::platform::kingdoms().demo_name,
           Kind::base_game, {}, {}, k_files_kingdoms_demo},
    Bundle{"kingdoms-boneyards", "The Boneyards", Kind::expansion, k_extends_kingdoms, {},
           k_files_kingdoms_boneyards},
};
constexpr size_t k_bundle_count = sizeof k_bundles / sizeof k_bundles[0];

constexpr Installer installer_of(std::string_view role, InstallerKind kind) {
    const oa::platform::HashedInstaller* hashed =
        oa::platform::installer_with_role(oa::platform::total_annihilation(), role);
    if (hashed == nullptr)
        return {};
    return Installer{
        hashed->file.file_name,
        kind,
        hashed->file.size_bytes,
        oa::base::sha256::parse_hex(hashed->file.sha256_hex).value(),
    };
}

constexpr Installer k_installers[]{
    installer_of("windows_pack", InstallerKind::windows),
    installer_of("macos_pack", InstallerKind::macos),
    installer_of("older_mac_pack", InstallerKind::older_mac),
};
constexpr size_t k_installer_count = sizeof k_installers / sizeof k_installers[0];

