// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms, the Iron Plague and the Kingdoms demo. Each line is a file the
// bundle copies, with its size and SHA-256 measured from the reference
// install: the data archives, the map packages, the music, the movies and
// the small files read beside them. Programs, manuals and the store patch
// are not files of a bundle.
constexpr std::string_view k_src_boneyards_hpi[]{"boneyards.hpi"};
constexpr oa::base::sha256::Digest k_dig_boneyards_hpi[]{oa::base::sha256::parse_hex(
    "dfd87d26cc669b44ad39938c1637ac6af5e7447f550cc192841a9299a8eecc77").value()};
constexpr std::string_view k_src_boneyards2_hpi[]{"boneyards2.hpi"};
constexpr oa::base::sha256::Digest k_dig_boneyards2_hpi[]{oa::base::sha256::parse_hex(
    "0c15b908c4c5a73a6c5e2ea0805d6116910041957c46d02b729d26f1f94d0e76").value()};
constexpr std::string_view k_src_data_hpi[]{"data.hpi"};
constexpr oa::base::sha256::Digest k_dig_data_hpi[]{oa::base::sha256::parse_hex(
    "3a489d9169af350db2153262421f503b9dfb89fded260e30e7e06eb72427c0d6").value()};
constexpr std::string_view k_src_english_hpi[]{"english.hpi"};
constexpr oa::base::sha256::Digest k_dig_english_hpi[]{oa::base::sha256::parse_hex(
    "d6812403790948981f034a03e3c25a5d8b0789a8ffda0bdb68e705c81787c6b5").value()};
constexpr std::string_view k_src_Jersey_hpi[]{"Jersey.hpi"};
constexpr oa::base::sha256::Digest k_dig_Jersey_hpi[]{oa::base::sha256::parse_hex(
    "9a6f15b2537cf40219050f01427ff13b340925d820787a65c8bb26d86f87e37e").value()};
constexpr std::string_view k_src_maps_hpi[]{"maps.hpi"};
constexpr oa::base::sha256::Digest k_dig_maps_hpi[]{oa::base::sha256::parse_hex(
    "0ca79f9be67afe84d3750a5705741f01ab3b6ad967bbed0b2cb8595097d17b31").value()};
constexpr std::string_view k_src_meta_hpi[]{"meta.hpi"};
constexpr oa::base::sha256::Digest k_dig_meta_hpi[]{oa::base::sha256::parse_hex(
    "fe6d90d3603b854759a492aa07f0f3c93664cc6e90507c0b7404aedce5d8a147").value()};
constexpr std::string_view k_src_missions_hpi[]{"missions.hpi"};
constexpr oa::base::sha256::Digest k_dig_missions_hpi[]{oa::base::sha256::parse_hex(
    "a8423768a8a832360b1ca420ccb30634a717e335ac3d6d560c94ac4d19e2ab0b").value()};
constexpr std::string_view k_src_sections_hpi[]{"sections.hpi"};
constexpr oa::base::sha256::Digest k_dig_sections_hpi[]{oa::base::sha256::parse_hex(
    "a55561b6572c3f42f6da84d3aaed4256398eca7b2a593e1acffc8485aa175b4f").value()};
constexpr std::string_view k_src_terrain_hpi[]{"terrain.hpi"};
constexpr oa::base::sha256::Digest k_dig_terrain_hpi[]{oa::base::sha256::parse_hex(
    "9486cfd0df19d356099170ad01f84b9c990c0e9c0683906982b2bcb34ad229eb").value()};
constexpr std::string_view k_src_V2Rocket_hpi[]{"V2Rocket.hpi"};
constexpr oa::base::sha256::Digest k_dig_V2Rocket_hpi[]{oa::base::sha256::parse_hex(
    "c8e1d3f0e40cb1b3f1b22a8b2f9088dd20f70af8771fa512aa67de4319639fca").value()};
constexpr std::string_view k_src_V3Rocket_hpi[]{"V3Rocket.hpi"};
constexpr oa::base::sha256::Digest k_dig_V3Rocket_hpi[]{oa::base::sha256::parse_hex(
    "2c071a66e2388a9c93ea859b6c635b8508d6d2c59e7b85815cd4a2261e3bc7a7").value()};
constexpr std::string_view k_src_Startup_tdf[]{"Startup.tdf"};
constexpr oa::base::sha256::Digest k_dig_Startup_tdf[]{oa::base::sha256::parse_hex(
    "889a9c644256cf135cf5381b60462334e0a15a6653ffbbf8fb9983b2b9c662d3").value()};
constexpr std::string_view k_src_Keys_TDF[]{"Keys.TDF"};
constexpr oa::base::sha256::Digest k_dig_Keys_TDF[]{oa::base::sha256::parse_hex(
    "125c8b9a306e97cd05b03a3afe80db821f2ae6eb3e8ba59ef0bd089cc26eaa92").value()};
constexpr std::string_view k_src_00000407_256[]{"00000407.256"};
constexpr oa::base::sha256::Digest k_dig_00000407_256[]{oa::base::sha256::parse_hex(
    "53b3d1f764b6802ea6ae953b27e813dfd164955fac444f5f5ce85387010b9df1").value()};
constexpr std::string_view k_src_00000409_256[]{"00000409.256"};
constexpr oa::base::sha256::Digest k_dig_00000409_256[]{oa::base::sha256::parse_hex(
    "53b3d1f764b6802ea6ae953b27e813dfd164955fac444f5f5ce85387010b9df1").value()};
constexpr std::string_view k_src_0000040a_256[]{"0000040a.256"};
constexpr oa::base::sha256::Digest k_dig_0000040a_256[]{oa::base::sha256::parse_hex(
    "53b3d1f764b6802ea6ae953b27e813dfd164955fac444f5f5ce85387010b9df1").value()};
constexpr std::string_view k_src_0000040c_256[]{"0000040c.256"};
constexpr oa::base::sha256::Digest k_dig_0000040c_256[]{oa::base::sha256::parse_hex(
    "53b3d1f764b6802ea6ae953b27e813dfd164955fac444f5f5ce85387010b9df1").value()};
constexpr std::string_view k_src_00000410_256[]{"00000410.256"};
constexpr oa::base::sha256::Digest k_dig_00000410_256[]{oa::base::sha256::parse_hex(
    "53b3d1f764b6802ea6ae953b27e813dfd164955fac444f5f5ce85387010b9df1").value()};
constexpr std::string_view k_src_kingdoms_esk[]{"kingdoms.esk"};
constexpr oa::base::sha256::Digest k_dig_kingdoms_esk[]{oa::base::sha256::parse_hex(
    "38f507fe64a54e03edfafeb8a96c99a2d09581b498039b653c42e65b4e7ab016").value()};
constexpr std::string_view k_src_Kingdoms_key[]{"Kingdoms.key"};
constexpr oa::base::sha256::Digest k_dig_Kingdoms_key[]{oa::base::sha256::parse_hex(
    "05ce964fe2763b83a3d9e55af81d3d4c4fbb0a4214b390da021bc9bc5ec34db2").value()};
constexpr std::string_view k_src_kingdoms_mmz[]{"kingdoms.mmz"};
constexpr oa::base::sha256::Digest k_dig_kingdoms_mmz[]{oa::base::sha256::parse_hex(
    "5ba8d1d5295f554accfd570fe7c2dced2378f65e1c1157cd023226eb89ca3645").value()};
constexpr std::string_view k_src_KINGDOMS_ID[]{"KINGDOMS.ID"};
constexpr oa::base::sha256::Digest k_dig_KINGDOMS_ID[]{oa::base::sha256::parse_hex(
    "7c9161af2082e69e612dc93b1efd8c7520b05e9d659add148998c530e6f066de").value()};
constexpr std::string_view k_src_Maps__Adamantine_Gate_kmp[]{"Maps/ Adamantine Gate.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Adamantine_Gate_kmp[]{oa::base::sha256::parse_hex(
    "67f4c6ba91b4c7f86fc995d12156e03bcea471bf1e15dd437f862943e571c32a").value()};
constexpr std::string_view k_src_Maps__Aibel_s_Seaport_kmp[]{"Maps/ Aibel's Seaport.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Aibel_s_Seaport_kmp[]{oa::base::sha256::parse_hex(
    "4b56031ffc626e8539e483bc62da32490f4c71c94c2dacb4349548f632c41522").value()};
constexpr std::string_view k_src_Maps__Alchemist_Glen_kmp[]{"Maps/ Alchemist Glen.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Alchemist_Glen_kmp[]{oa::base::sha256::parse_hex(
    "3aff2449694f96b7798ca26c496028a91939317e84e755814e0b06df4bd7b89a").value()};
constexpr std::string_view k_src_Maps__Arches_of_Zhon_kmp[]{"Maps/ Arches of Zhon.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Arches_of_Zhon_kmp[]{oa::base::sha256::parse_hex(
    "89f2991efe4c0b004fdecb14d669cf82275c5f5feda7b38ccbe28e10841ae5cf").value()};
constexpr std::string_view k_src_Maps__Barb_Coast_kmp[]{"Maps/ Barb Coast.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Barb_Coast_kmp[]{oa::base::sha256::parse_hex(
    "fa8d358b732e8af500c111f06f17b277dfb2a44a8a189b7e58e302c32d3c31c0").value()};
constexpr std::string_view k_src_Maps__Bay_of_Mist_kmp[]{"Maps/ Bay of Mist.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Bay_of_Mist_kmp[]{oa::base::sha256::parse_hex(
    "29096f1af755714b482c541f717183b872565444e5301e1b665a8f90d4bcf8aa").value()};
constexpr std::string_view k_src_Maps__Bell_Toll_kmp[]{"Maps/ Bell Toll.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Bell_Toll_kmp[]{oa::base::sha256::parse_hex(
    "3ad3942942e5dd4c3b6dd2d89327e0ee8964b87f1550e650dcffd05694b79657").value()};
constexpr std::string_view k_src_Maps__Black_Forest_kmp[]{"Maps/ Black Forest.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Black_Forest_kmp[]{oa::base::sha256::parse_hex(
    "b961bb341e808c6997c6006193578ec15595d7da7da156d41f53b1a8c4302d61").value()};
constexpr std::string_view k_src_Maps__Blood_Feud_kmp[]{"Maps/ Blood Feud.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Blood_Feud_kmp[]{oa::base::sha256::parse_hex(
    "c7dfa9ec4276a1b537467ae0a85bc5c4757d10f5c590d71c351ee8c2b789b4ae").value()};
constexpr std::string_view k_src_Maps__Brandon_s_Woods_kmp[]{"Maps/ Brandon's Woods.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Brandon_s_Woods_kmp[]{oa::base::sha256::parse_hex(
    "65b39d6b911cf0ae3999be3312299f44f63bc42fabc5239e71ae6fe0cafe178d").value()};
constexpr std::string_view k_src_Maps__Burial_Mound_kmp[]{"Maps/ Burial Mound.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Burial_Mound_kmp[]{oa::base::sha256::parse_hex(
    "804a4876088ad245a8de1be08f7b3c6e4d72beab9d38dcdb02c4790eeee4ca73").value()};
constexpr std::string_view k_src_Maps__Caer_Conlin_kmp[]{"Maps/ Caer Conlin.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Caer_Conlin_kmp[]{oa::base::sha256::parse_hex(
    "672fc9aca68106e9ba6768d7d5b2e8d79f8f4f7dc0100c93f367a6bef0ec2915").value()};
constexpr std::string_view k_src_Maps__Canal_Crossing_kmp[]{"Maps/ Canal Crossing.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Canal_Crossing_kmp[]{oa::base::sha256::parse_hex(
    "369ed8a7068098f956f72db5fe20f548448239a4e10fbc8610c0020cf5ff2979").value()};
constexpr std::string_view k_src_Maps__Canal_Walls_kmp[]{"Maps/ Canal Walls.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Canal_Walls_kmp[]{oa::base::sha256::parse_hex(
    "3c03f9f1d43e2928f65fbf3fd61d563e0802c3a14b919cfcbcce71fb44fd8d57").value()};
constexpr std::string_view k_src_Maps__Cauldron_Waters_kmp[]{"Maps/ Cauldron Waters.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Cauldron_Waters_kmp[]{oa::base::sha256::parse_hex(
    "7edebf1ba10bda304665cf97a071423c5029821c02bffe89361fda9f78d20dd8").value()};
constexpr std::string_view k_src_Maps__Clan_Village_kmp[]{"Maps/ Clan Village.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Clan_Village_kmp[]{oa::base::sha256::parse_hex(
    "d43e6f416f2891b142846fc5b6320937b7383ecfd43682261f6d64f3d95bb66e").value()};
constexpr std::string_view k_src_Maps__Crab_Cove_kmp[]{"Maps/ Crab Cove.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Crab_Cove_kmp[]{oa::base::sha256::parse_hex(
    "c66e7eb68711d10b95a45f515b52bc95f7fe18315950a5326ae62a4a178f997d").value()};
constexpr std::string_view k_src_Maps__Crash_Barrens_kmp[]{"Maps/ Crash Barrens.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Crash_Barrens_kmp[]{oa::base::sha256::parse_hex(
    "7086e78ec1a3c0b715161a9508a055df85e3cd5b2a9b4ed2357468e66c3988f2").value()};
constexpr std::string_view k_src_Maps__Crossings_kmp[]{"Maps/ Crossings.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Crossings_kmp[]{oa::base::sha256::parse_hex(
    "267143b177e29b23115f989d646fbde1b1ae728f2a208b67c9809b440eeb32f7").value()};
constexpr std::string_view k_src_Maps__Cursed_Temple_kmp[]{"Maps/ Cursed Temple.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Cursed_Temple_kmp[]{oa::base::sha256::parse_hex(
    "695a4fce24db3cf3572f1ce2224fba0453db82f260ae984cadbfb1bc44112047").value()};
constexpr std::string_view k_src_Maps__Dan_gel_Ravine_kmp[]{"Maps/ Dan'gel Ravine.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Dan_gel_Ravine_kmp[]{oa::base::sha256::parse_hex(
    "13ca5f47f89004208f80bef9a13b328846f0f5d338bbe0c04b52b8c301c73126").value()};
constexpr std::string_view k_src_Maps__Dancing_River_kmp[]{"Maps/ Dancing River.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Dancing_River_kmp[]{oa::base::sha256::parse_hex(
    "27d06957847b9a532a78070aaea394fb6648903f0937adf9bbcbc65604f6d386").value()};
constexpr std::string_view k_src_Maps__Drake_Point_kmp[]{"Maps/ Drake Point.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Drake_Point_kmp[]{oa::base::sha256::parse_hex(
    "191c910865039338ac3c6bba7e0268537464a96c66071236644f9b7e3a806daf").value()};
constexpr std::string_view k_src_Maps__Dreadrock_Canal_kmp[]{"Maps/ Dreadrock Canal.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Dreadrock_Canal_kmp[]{oa::base::sha256::parse_hex(
    "f9313a4b44630cc8ee5502ecafde9cff3b5872f114234051543be26a06ce21a7").value()};
constexpr std::string_view k_src_Maps__Drialia_s_Cliffs_kmp[]{"Maps/ Drialia's Cliffs.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Drialia_s_Cliffs_kmp[]{oa::base::sha256::parse_hex(
    "075807f8c8e28034ed439fdc63643c3df5048e9896427ece9cd8d3724c395543").value()};
constexpr std::string_view k_src_Maps__Dry_Ring_kmp[]{"Maps/ Dry Ring.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Dry_Ring_kmp[]{oa::base::sha256::parse_hex(
    "cfabf0702b3918a9804bd091d1c35f8e7f3b10a97b9f799c66133ca83e8b3df9").value()};
constexpr std::string_view k_src_Maps__East_Kaluen_kmp[]{"Maps/ East Kaluen.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__East_Kaluen_kmp[]{oa::base::sha256::parse_hex(
    "40f827876569bc10e2e248559bd3f136933716da83926181b732026cb25adc8f").value()};
constexpr std::string_view k_src_Maps__Edmont_s_Field_kmp[]{"Maps/ Edmont's Field.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Edmont_s_Field_kmp[]{oa::base::sha256::parse_hex(
    "258956177523cbd8198369b290c43210f184c8a22633fe016014fecaa0bb5045").value()};
constexpr std::string_view k_src_Maps__Endocott_Isle_kmp[]{"Maps/ Endocott Isle.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Endocott_Isle_kmp[]{oa::base::sha256::parse_hex(
    "a7a5cfd4e8db94bcf7c53d71b0245536963a8fb1c1be58996cabb3613ed0b303").value()};
constexpr std::string_view k_src_Maps__Ensign_s_Lament_kmp[]{"Maps/ Ensign's Lament.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Ensign_s_Lament_kmp[]{oa::base::sha256::parse_hex(
    "b13ecdda442c9d9cf30e5e58b1880053ec5880aed4627fc44d1fbec3a3de2eb5").value()};
constexpr std::string_view k_src_Maps__Evergreen_Ridge_kmp[]{"Maps/ Evergreen Ridge.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Evergreen_Ridge_kmp[]{oa::base::sha256::parse_hex(
    "2396e2f52a7a83de7e632b3da5712f51eae3d01ef8647f1b3b1a0fe900c50631").value()};
constexpr std::string_view k_src_Maps__Extinct_Volcano_kmp[]{"Maps/ Extinct Volcano.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Extinct_Volcano_kmp[]{oa::base::sha256::parse_hex(
    "5b64f92e52cbc2d4b8dc918d29c023142f01a5ae2e0054554804255db98ae9ed").value()};
constexpr std::string_view k_src_Maps__Fallow_Fields_kmp[]{"Maps/ Fallow Fields.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Fallow_Fields_kmp[]{oa::base::sha256::parse_hex(
    "aeaa734463e6712bd2794a3c1d915e5626993d38f88d845af6a4c982b2b872dd").value()};
constexpr std::string_view k_src_Maps__Fel_Doom_kmp[]{"Maps/ Fel Doom.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Fel_Doom_kmp[]{oa::base::sha256::parse_hex(
    "27856cd0d2ae306be45e15576571f5328b956fe76cc7b7370bcd9f2002b77e9f").value()};
constexpr std::string_view k_src_Maps__Fey_Citadel_kmp[]{"Maps/ Fey Citadel.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Fey_Citadel_kmp[]{oa::base::sha256::parse_hex(
    "932caf1a1091583619e485f4c38aefbc44b1731a2cfa63b6346306d1c5c387de").value()};
constexpr std::string_view k_src_Maps__Field_of_Dasanko_kmp[]{"Maps/ Field of Dasanko.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Field_of_Dasanko_kmp[]{oa::base::sha256::parse_hex(
    "d339dd5c14405a7b7e10f88487bad2e3f36534a4a4d8b89a4ae8a10901535e0b").value()};
constexpr std::string_view k_src_Maps__Fire_Ant_Field_kmp[]{"Maps/ Fire Ant Field.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Fire_Ant_Field_kmp[]{oa::base::sha256::parse_hex(
    "b17285af3edb344da7381e33a7f25ce24446e2ec5a1c5015f1f6d55d0f1323a9").value()};
constexpr std::string_view k_src_Maps__Fossil_Cleft_kmp[]{"Maps/ Fossil Cleft.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Fossil_Cleft_kmp[]{oa::base::sha256::parse_hex(
    "9504e0bde143de53e7f466078ccbdda429dd9e254a6f109b1ded3d2cbf57cdcc").value()};
constexpr std::string_view k_src_Maps__Fountainhead_kmp[]{"Maps/ Fountainhead.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Fountainhead_kmp[]{oa::base::sha256::parse_hex(
    "e1aa2a72e7394af34b8043ebf9667f2bf4326ae74175ad80fd02e46fbb137c23").value()};
constexpr std::string_view k_src_Maps__Four_Barracks_kmp[]{"Maps/ Four Barracks.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Four_Barracks_kmp[]{oa::base::sha256::parse_hex(
    "b3100ce51486d4ad81b35ecaf5b56ee1d93be60a67dadf8ea3561995d3d2f1ea").value()};
constexpr std::string_view k_src_Maps__Gaerion_Wood_kmp[]{"Maps/ Gaerion Wood.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Gaerion_Wood_kmp[]{oa::base::sha256::parse_hex(
    "273977606960741522c3cdcb267e829ff98c5ffc759710ad11b5f9ecf32316df").value()};
constexpr std::string_view k_src_Maps__Ghost_Shipping_kmp[]{"Maps/ Ghost Shipping.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Ghost_Shipping_kmp[]{oa::base::sha256::parse_hex(
    "3ee788ae521c73e5a75527d620ab65d6d3e909b4cde448ec09510f0fac01b723").value()};
constexpr std::string_view k_src_Maps__Green_Island_kmp[]{"Maps/ Green Island.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Green_Island_kmp[]{oa::base::sha256::parse_hex(
    "71e8f0a96209abcae7a4bad99de44fcabdacd19ccbe946c3b476c9aff34ffc96").value()};
constexpr std::string_view k_src_Maps__Greenstone_Point_kmp[]{"Maps/ Greenstone Point.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Greenstone_Point_kmp[]{oa::base::sha256::parse_hex(
    "2f72fb428b45ac23ec0d3af73e3dfe2119522504b002ec334ac1c41e3f14075e").value()};
constexpr std::string_view k_src_Maps__Greenwater_kmp[]{"Maps/ Greenwater.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Greenwater_kmp[]{oa::base::sha256::parse_hex(
    "d2edb147110b843b821c211e87a36874d04ac8110d88bd0ca52766a70763c7d0").value()};
constexpr std::string_view k_src_Maps__Grimm_Farms_kmp[]{"Maps/ Grimm Farms.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Grimm_Farms_kmp[]{oa::base::sha256::parse_hex(
    "f5c1a54366e16f1cf8d9e4bf9be89ca542223786eb05c7e10a952778a1d46725").value()};
constexpr std::string_view k_src_Maps__Hall_of_Heroes_kmp[]{"Maps/ Hall of Heroes.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Hall_of_Heroes_kmp[]{oa::base::sha256::parse_hex(
    "84744c9207300735b954dd19830541e48ff8d0692ca11c09cdd3e72f06311298").value()};
constexpr std::string_view k_src_Maps__Hallowed_River_kmp[]{"Maps/ Hallowed River.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Hallowed_River_kmp[]{oa::base::sha256::parse_hex(
    "d5e21a407fb477b17d60ed117fa5e3e5630ff350a79aa4ad8dfdccc35fa2caf3").value()};
constexpr std::string_view k_src_Maps__Hanging_Gardens_kmp[]{"Maps/ Hanging Gardens.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Hanging_Gardens_kmp[]{oa::base::sha256::parse_hex(
    "f33fa7f5fdef4c6075ee7c6b80acda530a1fcb480ef056b104b69ddbf6665436").value()};
constexpr std::string_view k_src_Maps__Harsh_Dunes_kmp[]{"Maps/ Harsh Dunes.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Harsh_Dunes_kmp[]{oa::base::sha256::parse_hex(
    "f53afd1643b988a4b64dfa0f418689942d174b59f4fb3f66b0f6b53fa1d7fe4a").value()};
constexpr std::string_view k_src_Maps__Hedgemaze_kmp[]{"Maps/ Hedgemaze.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Hedgemaze_kmp[]{oa::base::sha256::parse_hex(
    "df213899c85ddb4e60e5fb022abd0200b138c039818bf499043443e2b4dbc438").value()};
constexpr std::string_view k_src_Maps__Highland_Village_kmp[]{"Maps/ Highland Village.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Highland_Village_kmp[]{oa::base::sha256::parse_hex(
    "909c797bf9e22742a823d3a69326e60a667247e83e5212f07989a116dd2a59ce").value()};
constexpr std::string_view k_src_Maps__Hillspire_Vista_kmp[]{"Maps/ Hillspire Vista.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Hillspire_Vista_kmp[]{oa::base::sha256::parse_hex(
    "cb222280006f1c502f465f8c3918c2658570add2c2d7d263f23522efa4901f10").value()};
constexpr std::string_view k_src_Maps__Human_Menagerie_kmp[]{"Maps/ Human Menagerie.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Human_Menagerie_kmp[]{oa::base::sha256::parse_hex(
    "1c489ca808ef9008eadb55f58e6f7c6bf2de4be243e7407e5077f9843dca9393").value()};
constexpr std::string_view k_src_Maps__Icy_Peaks_kmp[]{"Maps/ Icy Peaks.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Icy_Peaks_kmp[]{oa::base::sha256::parse_hex(
    "0fc0e6ffb4c482de76e97a5a808b54044a2323d76a96ec600724fb3bdf8bb64b").value()};
constexpr std::string_view k_src_Maps__Ihom_Coast_kmp[]{"Maps/ Ihom Coast.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Ihom_Coast_kmp[]{oa::base::sha256::parse_hex(
    "6dbde41a078ebc5ec2fdb234039bef062c7d0af1486a15a5441556f7c3996b35").value()};
constexpr std::string_view k_src_Maps__Ill_Fens_kmp[]{"Maps/ Ill Fens.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Ill_Fens_kmp[]{oa::base::sha256::parse_hex(
    "8e39a5d85c3b0ccf9f35dfc033bd0bab3031d73742b25223257fa54635ace3dd").value()};
constexpr std::string_view k_src_Maps__Inclined_Forest_kmp[]{"Maps/ Inclined Forest.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Inclined_Forest_kmp[]{oa::base::sha256::parse_hex(
    "8dc482d3ee6798bb1ac4d201e25edfc76603562a132f43453fca438a73ed9adb").value()};
constexpr std::string_view k_src_Maps__Into_the_Woods_kmp[]{"Maps/ Into the Woods.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Into_the_Woods_kmp[]{oa::base::sha256::parse_hex(
    "329ba46d87fdc15410146d64c524fe4497a2ab28377230f3ee66101e029d4ced").value()};
constexpr std::string_view k_src_Maps__Invasion_Bluffs_kmp[]{"Maps/ Invasion Bluffs.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Invasion_Bluffs_kmp[]{oa::base::sha256::parse_hex(
    "59e6f2d7ce429b01e264d2da5232c3bee45fb6f27f3fdfe60c3db545d3aab3ae").value()};
constexpr std::string_view k_src_Maps__Inwaari_Temple_kmp[]{"Maps/ Inwaari Temple.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Inwaari_Temple_kmp[]{oa::base::sha256::parse_hex(
    "6656caa6812f8d88fedbd6a2a162cb0625e4bcc4093a636a9df82e86709c229d").value()};
constexpr std::string_view k_src_Maps__Inzacata_kmp[]{"Maps/ Inzacata.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Inzacata_kmp[]{oa::base::sha256::parse_hex(
    "8b5f35ec564cd6206c50c1e3ab75711358fd8df03a81582dd7a5acd1931e7de2").value()};
constexpr std::string_view k_src_Maps__Iobar_s_Theatre_kmp[]{"Maps/ Iobar's Theatre.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Iobar_s_Theatre_kmp[]{oa::base::sha256::parse_hex(
    "9ffd2de73252393998afe28e6875172238c658210e425b8fe7071a7dd5fc84af").value()};
constexpr std::string_view k_src_Maps__Irontaste_Lake_kmp[]{"Maps/ Irontaste Lake.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Irontaste_Lake_kmp[]{oa::base::sha256::parse_hex(
    "f1102002b0b9ded85e8c982bad6eee15e319efd353a75e424d79913f6a8d9871").value()};
constexpr std::string_view k_src_Maps__Isle_of_Sand_kmp[]{"Maps/ Isle of Sand.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Isle_of_Sand_kmp[]{oa::base::sha256::parse_hex(
    "a09ad2e345482c34ea80080452961f7023ca30b0da41d608d2c8ea65b21e4bd6").value()};
constexpr std::string_view k_src_Maps__Ivy_Mountains_kmp[]{"Maps/ Ivy Mountains.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Ivy_Mountains_kmp[]{oa::base::sha256::parse_hex(
    "60f563aed2891a392f7edc04980dcba81f786a0bdbf2b181993f2d85b06d448c").value()};
constexpr std::string_view k_src_Maps__Jungle_Adventure_kmp[]{"Maps/ Jungle Adventure.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Jungle_Adventure_kmp[]{oa::base::sha256::parse_hex(
    "137bff95bd08bc65cc92e4f49e6659d02005907be878093f7aee8e1ddd020faa").value()};
constexpr std::string_view k_src_Maps__Jungle_Hunt_kmp[]{"Maps/ Jungle Hunt.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Jungle_Hunt_kmp[]{oa::base::sha256::parse_hex(
    "870795b2aeb54350c3ad7c7cda5efbe0de2d935e7d5c37218bace32abcc7c012").value()};
constexpr std::string_view k_src_Maps__Jungle_Island_kmp[]{"Maps/ Jungle Island.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Jungle_Island_kmp[]{oa::base::sha256::parse_hex(
    "4d2a25e854efe9c5e7b3429da6c02cb9a6c3aeb0e2014e9338fe1259ee2964bc").value()};
constexpr std::string_view k_src_Maps__Kandran_Moat_kmp[]{"Maps/ Kandran Moat.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Kandran_Moat_kmp[]{oa::base::sha256::parse_hex(
    "b8bcadc7fac45ee4076cb765b17dbe63c77c2ce2ce142802332dbbbad2f1b06f").value()};
constexpr std::string_view k_src_Maps__Kingmaker_Isle_kmp[]{"Maps/ Kingmaker Isle.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Kingmaker_Isle_kmp[]{oa::base::sha256::parse_hex(
    "5bfe5c46c2f65bd392a64c2572b52bb05b7675b23cf75de8a3e5feac4f597e61").value()};
constexpr std::string_view k_src_Maps__Kraken_Temple_kmp[]{"Maps/ Kraken Temple.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Kraken_Temple_kmp[]{oa::base::sha256::parse_hex(
    "e940dce72389e10dd57c167e2a96c55f718903d037b1ba62d3a0948608c6cb7f").value()};
constexpr std::string_view k_src_Maps__Lantern_District_kmp[]{"Maps/ Lantern District.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Lantern_District_kmp[]{oa::base::sha256::parse_hex(
    "b78a2c9e1b90c2be427d67f62a4a184347204fb48d7c5c583026049a263f7ac6").value()};
constexpr std::string_view k_src_Maps__Lieber_s_Project_kmp[]{"Maps/ Lieber's Project.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Lieber_s_Project_kmp[]{oa::base::sha256::parse_hex(
    "ae0735fa615009f0370acdcee423dec168c1810cfeeb74767b629d0560862e0d").value()};
constexpr std::string_view k_src_Maps__Living_Wastes_kmp[]{"Maps/ Living Wastes.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Living_Wastes_kmp[]{oa::base::sha256::parse_hex(
    "d8a68eb7f6c95c680b3072a8634f817e9d4438c99454a10e8dcc35d2b68c4fcb").value()};
constexpr std::string_view k_src_Maps__Lobster_Manor_kmp[]{"Maps/ Lobster Manor.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Lobster_Manor_kmp[]{oa::base::sha256::parse_hex(
    "8ccfdbe59f82ced49241b72a517766a0dff51e67182817c9d8ca924ed5c952e0").value()};
constexpr std::string_view k_src_Maps__Long_Canal_kmp[]{"Maps/ Long Canal.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Long_Canal_kmp[]{oa::base::sha256::parse_hex(
    "6a607e2c4963e695194ad03a3509e94342004db15d0928458c7c32ea34c655b8").value()};
constexpr std::string_view k_src_Maps__Lost_River_Valley_kmp[]{"Maps/ Lost River Valley.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Lost_River_Valley_kmp[]{oa::base::sha256::parse_hex(
    "b5046db27fef988b55345f06a3f3dfe7f48483070d6c607421267bcb7fa24581").value()};
constexpr std::string_view k_src_Maps__M_hari_Outskirts_kmp[]{"Maps/ M'hari Outskirts.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__M_hari_Outskirts_kmp[]{oa::base::sha256::parse_hex(
    "a17656b6805d595aab653a896b049721760e422908b5b863121e87b36d5f3578").value()};
constexpr std::string_view k_src_Maps__Mana_Quarry_kmp[]{"Maps/ Mana Quarry.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Mana_Quarry_kmp[]{oa::base::sha256::parse_hex(
    "5fc56602d1e8ef2d09fa0997dc42b875f121574abc31eb7fb9fa524678e54b22").value()};
constexpr std::string_view k_src_Maps__Manorhome_kmp[]{"Maps/ Manorhome.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Manorhome_kmp[]{oa::base::sha256::parse_hex(
    "f3ecea93cf414045be8cf4e8bf2e28e842c90707ec223e5388c41b6ff37cefff").value()};
constexpr std::string_view k_src_Maps__Marina_Largo_kmp[]{"Maps/ Marina Largo.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Marina_Largo_kmp[]{oa::base::sha256::parse_hex(
    "61712cf0b4ff6fb4c8cd3c2ea4e9a6f5b262d4703b9452143ef8ff3420e859f9").value()};
constexpr std::string_view k_src_Maps__Marlok_Bay_kmp[]{"Maps/ Marlok Bay.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Marlok_Bay_kmp[]{oa::base::sha256::parse_hex(
    "3de90c87c1b35b82adcd7a4932e5397d24a4a42efa6731ce5115bfd83ff34914").value()};
constexpr std::string_view k_src_Maps__Mateo_Grasslands_kmp[]{"Maps/ Mateo Grasslands.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Mateo_Grasslands_kmp[]{oa::base::sha256::parse_hex(
    "1b734718aa7596ec757c55acc5d081cd7d2b2c9f9ad36b9c74246b83dd8b62ef").value()};
constexpr std::string_view k_src_Maps__Mithril_Run_kmp[]{"Maps/ Mithril Run.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Mithril_Run_kmp[]{oa::base::sha256::parse_hex(
    "0580bca676bb4e5f33699849d6a2130a831edf45eac6fb02b74fd36a95f8052d").value()};
constexpr std::string_view k_src_Maps__Mogrium_Mound_kmp[]{"Maps/ Mogrium Mound.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Mogrium_Mound_kmp[]{oa::base::sha256::parse_hex(
    "a3244584f0132268636650a4f2784c6c246b53133e10de736bc357ceb7729034").value()};
constexpr std::string_view k_src_Maps__Mountain_Madness_kmp[]{"Maps/ Mountain Madness.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Mountain_Madness_kmp[]{oa::base::sha256::parse_hex(
    "86e943e0aa8f6b3c1d4e6f2535d6923de2d0fdc46c663b7c74ea31e1070255fb").value()};
constexpr std::string_view k_src_Maps__Mountain_Temple_kmp[]{"Maps/ Mountain Temple.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Mountain_Temple_kmp[]{oa::base::sha256::parse_hex(
    "6fd8f84baba1d1fb0c3ad6f09165728890e55750eebaeb403dccac3d9eaf6597").value()};
constexpr std::string_view k_src_Maps__Mud_Fern_Lakes_kmp[]{"Maps/ Mud Fern Lakes.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Mud_Fern_Lakes_kmp[]{oa::base::sha256::parse_hex(
    "e3f101bebd5cb397166e10e5c0e0deceb60614ae942ae7dcc9339fc3d453ed52").value()};
constexpr std::string_view k_src_Maps__Mukiltrom_Valley_kmp[]{"Maps/ Mukiltrom Valley.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Mukiltrom_Valley_kmp[]{oa::base::sha256::parse_hex(
    "3158487e7c91c45ce1061cebe668ad7859cfc5c2405734aabb684de8537d103b").value()};
constexpr std::string_view k_src_Maps__Narmer_Harbor_kmp[]{"Maps/ Narmer Harbor.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Narmer_Harbor_kmp[]{oa::base::sha256::parse_hex(
    "d0cd8a937214efcb01132be3e14148710769befd0ddfa0ab9b7e2e5704e13116").value()};
constexpr std::string_view k_src_Maps__Navigator_Island_kmp[]{"Maps/ Navigator Island.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Navigator_Island_kmp[]{oa::base::sha256::parse_hex(
    "c0c7a0f02d6572e8972a1269b40083cd0cde4f6770778667cd723288108e429d").value()};
constexpr std::string_view k_src_Maps__Neegam_s_Pass_kmp[]{"Maps/ Neegam's Pass.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Neegam_s_Pass_kmp[]{oa::base::sha256::parse_hex(
    "7f3726d9b7e2470d5c461330f9e1eb0de7bbc8d3cc62f658ad7399d894a4414b").value()};
constexpr std::string_view k_src_Maps__New_Hindigal_kmp[]{"Maps/ New Hindigal.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__New_Hindigal_kmp[]{oa::base::sha256::parse_hex(
    "6227f3329a58c82b1d658d1daaab5e907194515dbaf21fe730eaa6b85313777a").value()};
constexpr std::string_view k_src_Maps__Oggin_Landing_kmp[]{"Maps/ Oggin Landing.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Oggin_Landing_kmp[]{oa::base::sha256::parse_hex(
    "9834636f447b2433dc2ff7739f8273b84368b6432576cd8f3d813f60de1e6812").value()};
constexpr std::string_view k_src_Maps__Oldhenge_kmp[]{"Maps/ Oldhenge.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Oldhenge_kmp[]{oa::base::sha256::parse_hex(
    "d9de0a9ee1a2032e415ab2d19b600b222938a0874a2a502cf5d3a0e703fe293c").value()};
constexpr std::string_view k_src_Maps__Oracle_at_Pentus_kmp[]{"Maps/ Oracle at Pentus.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Oracle_at_Pentus_kmp[]{oa::base::sha256::parse_hex(
    "b9a6c9ed5814a0178f481be254ab93dbd7c2faf08a48c5de28adcbf265eb3b52").value()};
constexpr std::string_view k_src_Maps__Orc_Rocks_kmp[]{"Maps/ Orc Rocks.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Orc_Rocks_kmp[]{oa::base::sha256::parse_hex(
    "7e554e801342a0c04a4c845fdbf0d62af0fbcb7d1cc31d42a808b620b68878a2").value()};
constexpr std::string_view k_src_Maps__Overseer_Island_kmp[]{"Maps/ Overseer Island.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Overseer_Island_kmp[]{oa::base::sha256::parse_hex(
    "d0ca19f6bf2e4dcfc26c5eaf51379f404830aa4c18c8d7d6c85121177af99b3b").value()};
constexpr std::string_view k_src_Maps__Overseer_Plateau_kmp[]{"Maps/ Overseer Plateau.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Overseer_Plateau_kmp[]{oa::base::sha256::parse_hex(
    "fc56b1e81526f54d0af671149ef72c7713d61e89ece2f8473135db36e5b5cdd3").value()};
constexpr std::string_view k_src_Maps__Parched_Sea_kmp[]{"Maps/ Parched Sea.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Parched_Sea_kmp[]{oa::base::sha256::parse_hex(
    "7ae98ed0442eb737cb6d16abefa4ea7deccfabf277fa522a17f7ae711392f00e").value()};
constexpr std::string_view k_src_Maps__Path_of_Pardu_kmp[]{"Maps/ Path of Pardu.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Path_of_Pardu_kmp[]{oa::base::sha256::parse_hex(
    "89669334efe0ca78da57d57065350f106f1e723e7e36d5e0cf0d6759ae5bded6").value()};
constexpr std::string_view k_src_Maps__Peasant_Grove_kmp[]{"Maps/ Peasant Grove.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Peasant_Grove_kmp[]{oa::base::sha256::parse_hex(
    "2ab4c25490c8736c2d71f7619cac8275ff4ba222d90dfae64f8113921a7daac2").value()};
constexpr std::string_view k_src_Maps__Peninsular_Vina_kmp[]{"Maps/ Peninsular Vina.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Peninsular_Vina_kmp[]{oa::base::sha256::parse_hex(
    "5de5a323c92ac80e2fffdb2c6e7d25909a7b89e70de0ef7b4bcef7fb485a46c0").value()};
constexpr std::string_view k_src_Maps__Peream_Land_kmp[]{"Maps/ Peream Land.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Peream_Land_kmp[]{oa::base::sha256::parse_hex(
    "f329b25b2531cd348e7bc31282bd9a9f0e4184e1be3d89b229a0d3d6b47d16c4").value()};
constexpr std::string_view k_src_Maps__Phantom_Crest_kmp[]{"Maps/ Phantom Crest.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Phantom_Crest_kmp[]{oa::base::sha256::parse_hex(
    "ad0029a610ab29ac8b868e66fd439fcc4fd0d3c95d16ef953b3f18993444d5b7").value()};
constexpr std::string_view k_src_Maps__Plateau_Aerinarr_kmp[]{"Maps/ Plateau Aerinarr.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Plateau_Aerinarr_kmp[]{oa::base::sha256::parse_hex(
    "be407bf04aa335e5772e95c0846c422d0d4403bdc9f53b9daf3f38bca9992012").value()};
constexpr std::string_view k_src_Maps__Precipices_kmp[]{"Maps/ Precipices.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Precipices_kmp[]{oa::base::sha256::parse_hex(
    "5e407fd47374e883a1585154dbbb48ce61488492a6bacf60be5e1dcca8a6d727").value()};
constexpr std::string_view k_src_Maps__Qinzi_Plazas_kmp[]{"Maps/ Qinzi Plazas.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Qinzi_Plazas_kmp[]{oa::base::sha256::parse_hex(
    "b0882465d8e3354de4414b2fad97e50a2a269322e43ef0815dbd7fbb4bc4c47c").value()};
constexpr std::string_view k_src_Maps__Quartz_Springs_kmp[]{"Maps/ Quartz Springs.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Quartz_Springs_kmp[]{oa::base::sha256::parse_hex(
    "ea1faf79906aa2be77dfe904d581b62642d2cc948414376a17d9ce14266f3ac0").value()};
constexpr std::string_view k_src_Maps__Red_Rivers_kmp[]{"Maps/ Red Rivers.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Red_Rivers_kmp[]{oa::base::sha256::parse_hex(
    "0dd29a56641199259a81e6f05e29dfd1196ba2d8ed9edfbb54ed9a3551d2d01e").value()};
constexpr std::string_view k_src_Maps__Riverfork_Wood_kmp[]{"Maps/ Riverfork Wood.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Riverfork_Wood_kmp[]{oa::base::sha256::parse_hex(
    "267bb340e4e4c3758838bb07f0f3375d47fe13d1ed0cc448bceffc70af4b8827").value()};
constexpr std::string_view k_src_Maps__Riverlook_kmp[]{"Maps/ Riverlook.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Riverlook_kmp[]{oa::base::sha256::parse_hex(
    "93054c56d3918f6b6d8c297f105395252ee79143b8e40319ee24472ebd5805af").value()};
constexpr std::string_view k_src_Maps__Robber_Road_kmp[]{"Maps/ Robber Road.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Robber_Road_kmp[]{oa::base::sha256::parse_hex(
    "5df38d1b92776479fac4155df86c111771d94a6bfae55860285896a3006bf391").value()};
constexpr std::string_view k_src_Maps__Rump_s_Roost_kmp[]{"Maps/ Rump's Roost.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Rump_s_Roost_kmp[]{oa::base::sha256::parse_hex(
    "7be80bd9d3b86d62db9173f02c0c509050cdc5f53caf7e1683da94206389c528").value()};
constexpr std::string_view k_src_Maps__Rynn_s_Valley_kmp[]{"Maps/ Rynn's Valley.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Rynn_s_Valley_kmp[]{oa::base::sha256::parse_hex(
    "c43562a65e929ecc87b42df39db170e04889b402f3251c216a09ab4c57ff5a0e").value()};
constexpr std::string_view k_src_Maps__Salt_Pillars_kmp[]{"Maps/ Salt Pillars.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Salt_Pillars_kmp[]{oa::base::sha256::parse_hex(
    "3108e3598b2e28670e2055382dcbaf84dfa638e6d1ab9d0601d82b6dbf004f08").value()};
constexpr std::string_view k_src_Maps__Sandy_Shore_kmp[]{"Maps/ Sandy Shore.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Sandy_Shore_kmp[]{oa::base::sha256::parse_hex(
    "6febf977f247e176b52d05e85c8294260f9a5405df65eb18339236094a9c53f2").value()};
constexpr std::string_view k_src_Maps__Sardonic_Isles_kmp[]{"Maps/ Sardonic Isles.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Sardonic_Isles_kmp[]{oa::base::sha256::parse_hex(
    "a44e4981f64512b524dfa6d740c67a31be555d457acc104e6db719b9e4dde362").value()};
constexpr std::string_view k_src_Maps__Savage_Isle_kmp[]{"Maps/ Savage Isle.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Savage_Isle_kmp[]{oa::base::sha256::parse_hex(
    "631b5f26b8ad7add9ab95ddf476c70cf70a7f53c8cea2042eeb3d84b567a5644").value()};
constexpr std::string_view k_src_Maps__Scribe_s_Slough_kmp[]{"Maps/ Scribe's Slough.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Scribe_s_Slough_kmp[]{oa::base::sha256::parse_hex(
    "fe4e4d85055bec02205db85c57e016c6b969a2c36750f077c081c922aba2381b").value()};
constexpr std::string_view k_src_Maps__Sea_Castle_kmp[]{"Maps/ Sea Castle.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Sea_Castle_kmp[]{oa::base::sha256::parse_hex(
    "8883caf844ecf5877d15a9fc04987708917b868584872a9da29211ace234a6cf").value()};
constexpr std::string_view k_src_Maps__Sea_Snake_kmp[]{"Maps/ Sea Snake.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Sea_Snake_kmp[]{oa::base::sha256::parse_hex(
    "00352f87cfd7bdf15e82fd5eef2696d36a7d70e75fb661d88e795527ed453cb0").value()};
constexpr std::string_view k_src_Maps__Seas_of_Flame_kmp[]{"Maps/ Seas of Flame.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Seas_of_Flame_kmp[]{oa::base::sha256::parse_hex(
    "b402677c4f89acc0e3db404ce834e5f2cb8622b3d90f0dac8f6b58af11c86d93").value()};
constexpr std::string_view k_src_Maps__Seygon_Canal_kmp[]{"Maps/ Seygon Canal.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Seygon_Canal_kmp[]{oa::base::sha256::parse_hex(
    "0e5d8f7951c9ca3f2181cc5eaccd03f19cb3fe3b5e9947029b64f774eded55c0").value()};
constexpr std::string_view k_src_Maps__Shiaugh_Lakes_kmp[]{"Maps/ Shiaugh Lakes.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Shiaugh_Lakes_kmp[]{oa::base::sha256::parse_hex(
    "fd72f03bc98059ce2122641b6b7f2d177997cb8b74a60f35e5c965ec0c31eafd").value()};
constexpr std::string_view k_src_Maps__Shifting_Sands_kmp[]{"Maps/ Shifting Sands.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Shifting_Sands_kmp[]{oa::base::sha256::parse_hex(
    "a27d75d1d94f28316a61d627be0d283a788125e2f32acbc6202aa24fec54218d").value()};
constexpr std::string_view k_src_Maps__Signal_Pointe_kmp[]{"Maps/ Signal Pointe.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Signal_Pointe_kmp[]{oa::base::sha256::parse_hex(
    "ad987b8eca018dea3a8ec176a31047e18bdc2f38ef3788ab03e8fb747161e38e").value()};
constexpr std::string_view k_src_Maps__Sinibad_s_Cove_kmp[]{"Maps/ Sinibad's Cove.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Sinibad_s_Cove_kmp[]{oa::base::sha256::parse_hex(
    "ef2d2b901795b59dc9816cf8b275761b7791186de699111cdc04fcafb53d08ed").value()};
constexpr std::string_view k_src_Maps__Siren_Rocks_kmp[]{"Maps/ Siren Rocks.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Siren_Rocks_kmp[]{oa::base::sha256::parse_hex(
    "675088abba0f138a0abf848e0563d4b92d86241959a566633315e8f1310f02ac").value()};
constexpr std::string_view k_src_Maps__Slaver_Den_kmp[]{"Maps/ Slaver Den.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Slaver_Den_kmp[]{oa::base::sha256::parse_hex(
    "e1f4e1ab99cae2de37f03c40da4e667c50a72dfca7c6b26934b6fd45e73242ff").value()};
constexpr std::string_view k_src_Maps__Soulspit_kmp[]{"Maps/ Soulspit.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Soulspit_kmp[]{oa::base::sha256::parse_hex(
    "bf97c66b5c955f9dc209890b56fd396ab0777cc28daff9cf83eb1a517333a933").value()};
constexpr std::string_view k_src_Maps__Sparkly_Bay_kmp[]{"Maps/ Sparkly Bay.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Sparkly_Bay_kmp[]{oa::base::sha256::parse_hex(
    "20bd6e22b41ba1e03bf44e5c8adbdc2b3b93d54f155461cea8ceb65ec30eafd2").value()};
constexpr std::string_view k_src_Maps__Spectre_Keep_kmp[]{"Maps/ Spectre Keep.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Spectre_Keep_kmp[]{oa::base::sha256::parse_hex(
    "e2c1f491c34bd087f33722488a675123776b56e84a117b1b5391e265f20c592f").value()};
constexpr std::string_view k_src_Maps__Still_Lake_kmp[]{"Maps/ Still Lake.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Still_Lake_kmp[]{oa::base::sha256::parse_hex(
    "d98ec9e680857441c4130d02e590bbb0606cf3ab7a3ffbc9c7f2329c31b0ab21").value()};
constexpr std::string_view k_src_Maps__Stone_Baths_kmp[]{"Maps/ Stone Baths.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Stone_Baths_kmp[]{oa::base::sha256::parse_hex(
    "d2e3600bf27cb0c697ca24d3bed5fd352a821fd9fc12012307433f06c0893bca").value()};
constexpr std::string_view k_src_Maps__Streets_of_Pain_kmp[]{"Maps/ Streets of Pain.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Streets_of_Pain_kmp[]{oa::base::sha256::parse_hex(
    "3bd5c5ae8206113f70ea7ccbfa336e3bb7df1a9af0db64bebf083b242db4de00").value()};
constexpr std::string_view k_src_Maps__Syphon_Channels_kmp[]{"Maps/ Syphon Channels.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Syphon_Channels_kmp[]{oa::base::sha256::parse_hex(
    "c2b26331344958053f7d668337d65c5f0c424afba6d366527c3ab794b7fc3473").value()};
constexpr std::string_view k_src_Maps__Talgath_s_Toll_kmp[]{"Maps/ Talgath's Toll.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Talgath_s_Toll_kmp[]{oa::base::sha256::parse_hex(
    "41b7aeb953c8779f34c2301d3b38fce2d61dec683b7d64c3c22af3a71e660c8f").value()};
constexpr std::string_view k_src_Maps__Tartaglia_Narrows_kmp[]{"Maps/ Tartaglia Narrows.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Tartaglia_Narrows_kmp[]{oa::base::sha256::parse_hex(
    "f5e280b2e9402bea33b5852d02c84cbe581e3bbdf57ac238372c980b65e44e61").value()};
constexpr std::string_view k_src_Maps__Tarza_s_River_kmp[]{"Maps/ Tarza's River.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Tarza_s_River_kmp[]{oa::base::sha256::parse_hex(
    "d670ac56ca630dbf611cb11c00da126c0852f063bfd372bfe91ccb428033b80c").value()};
constexpr std::string_view k_src_Maps__Temple_of_Blood_kmp[]{"Maps/ Temple of Blood.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Temple_of_Blood_kmp[]{oa::base::sha256::parse_hex(
    "e72b8a2224618ba2b3440b0d82bed1af7c16e17ba7a97bad9ae415b244495f4a").value()};
constexpr std::string_view k_src_Maps__Tenfinger_Road_kmp[]{"Maps/ Tenfinger Road.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Tenfinger_Road_kmp[]{oa::base::sha256::parse_hex(
    "121bc71bde8e664961a5ca6aaa9ba701fe09817316bb99c8dfc6699fdd424605").value()};
constexpr std::string_view k_src_Maps__Terror_Hamlet_kmp[]{"Maps/ Terror Hamlet.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Terror_Hamlet_kmp[]{oa::base::sha256::parse_hex(
    "5d5808ee1f9132f938135efd744429f2b8ae849a4975c4b4aa0ff3d7e3a358d8").value()};
constexpr std::string_view k_src_Maps__Terror_Town_kmp[]{"Maps/ Terror Town.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Terror_Town_kmp[]{oa::base::sha256::parse_hex(
    "01ce66f9c8cc2acb886da5fa39474a7e78eab213702615bec74b804d8dd3c631").value()};
constexpr std::string_view k_src_Maps__The_Glavnos_kmp[]{"Maps/ The Glavnos.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__The_Glavnos_kmp[]{oa::base::sha256::parse_hex(
    "4f0c6e072965fd4756bf48039c203cfa8eeb656bc63daaf63304617c43be0218").value()};
constexpr std::string_view k_src_Maps__The_Lochs_kmp[]{"Maps/ The Lochs.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__The_Lochs_kmp[]{oa::base::sha256::parse_hex(
    "d4904fd5839b342f9a35665f2b60dd2ba3604557f9fae89d6c1444a794a564dd").value()};
constexpr std::string_view k_src_Maps__The_Magic_Knot_kmp[]{"Maps/ The Magic Knot.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__The_Magic_Knot_kmp[]{oa::base::sha256::parse_hex(
    "fd05d327fba59dc38abde32d74bfe29166ed5ef5512acb174bd995cf303b436b").value()};
constexpr std::string_view k_src_Maps__The_Muldoons_kmp[]{"Maps/ The Muldoons.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__The_Muldoons_kmp[]{oa::base::sha256::parse_hex(
    "7025f8f4deb7c0791deeb718126751b81252652ff8e8d22bba86548888fab699").value()};
constexpr std::string_view k_src_Maps__The_Quandary_kmp[]{"Maps/ The Quandary.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__The_Quandary_kmp[]{oa::base::sha256::parse_hex(
    "ef2deea919febe0fc4777668e450d44d5f13a9460a401f18b82a783cdf2ae0e7").value()};
constexpr std::string_view k_src_Maps__The_Sea_Wood_kmp[]{"Maps/ The Sea Wood.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__The_Sea_Wood_kmp[]{oa::base::sha256::parse_hex(
    "05e6f1e8c19c69b461a1b7df1e3fbb4a9b7fee73f555efff955aedbc7ce2b31c").value()};
constexpr std::string_view k_src_Maps__The_Vault_kmp[]{"Maps/ The Vault.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__The_Vault_kmp[]{oa::base::sha256::parse_hex(
    "df12d12bc3c8210c825b7dfc7f6f5ee6eff86253f6c102eb5f86b14f922ec30f").value()};
constexpr std::string_view k_src_Maps__Theatre_of_Cruelty_kmp[]{"Maps/ Theatre of Cruelty.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Theatre_of_Cruelty_kmp[]{oa::base::sha256::parse_hex(
    "e1bce15e0efe7640624c29cc2f5a36043911671348ebe948f5957607c798443c").value()};
constexpr std::string_view k_src_Maps__Thorn_Boscage_kmp[]{"Maps/ Thorn Boscage.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Thorn_Boscage_kmp[]{oa::base::sha256::parse_hex(
    "bc41cb446e8615fe52deabb4d6f6ddf9812e3457c899d25b5f02802105fcf481").value()};
constexpr std::string_view k_src_Maps__Three_Jewels_kmp[]{"Maps/ Three Jewels.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Three_Jewels_kmp[]{oa::base::sha256::parse_hex(
    "b952dae29ca4db8bc88efc03f92659775a9e4225e850fdadefcfe7c5573ca1e1").value()};
constexpr std::string_view k_src_Maps__Toad_River_kmp[]{"Maps/ Toad River.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Toad_River_kmp[]{oa::base::sha256::parse_hex(
    "90fada273de8032aaff7de126f84f36d674948720e04f52ae548044eda93f561").value()};
constexpr std::string_view k_src_Maps__Treehenge_kmp[]{"Maps/ Treehenge.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Treehenge_kmp[]{oa::base::sha256::parse_hex(
    "c039e7f24a977feece97049a7c6dcaa0ced2834c2f6a1315994930656a76bf45").value()};
constexpr std::string_view k_src_Maps__Tribal_Shores_kmp[]{"Maps/ Tribal Shores.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Tribal_Shores_kmp[]{oa::base::sha256::parse_hex(
    "685ea7efb29280e636b87cf5ad5e59635e54a4d59c7d4883cb3f71b44f106ef2").value()};
constexpr std::string_view k_src_Maps__Tribelands_kmp[]{"Maps/ Tribelands.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Tribelands_kmp[]{oa::base::sha256::parse_hex(
    "e1c5cd71c3d52b220b3bfee1ede884911ad666234c12efc634a9b489145c062f").value()};
constexpr std::string_view k_src_Maps__Troubled_Waters_kmp[]{"Maps/ Troubled Waters.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Troubled_Waters_kmp[]{oa::base::sha256::parse_hex(
    "7ac913bde23bdbabf5257ca4b7630d80c879e1019d2cf254da51febf034e7e83").value()};
constexpr std::string_view k_src_Maps__Twisted_Grove_kmp[]{"Maps/ Twisted Grove.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Twisted_Grove_kmp[]{oa::base::sha256::parse_hex(
    "012c25735b36cddf138d02c36e69b4ef43a0a71f4020dbb9a9332fa002bc37e8").value()};
constexpr std::string_view k_src_Maps__Twitching_Rock_kmp[]{"Maps/ Twitching Rock.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Twitching_Rock_kmp[]{oa::base::sha256::parse_hex(
    "c5caab384a3a69f41f451eb906b5e65b3fa0dcfdd1d2130912f3b04b22c60b95").value()};
constexpr std::string_view k_src_Maps__Two_Sins_kmp[]{"Maps/ Two Sins.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Two_Sins_kmp[]{oa::base::sha256::parse_hex(
    "e8bf6b3ce7699ad18636231f3d9cdd0c4061c9e265666de8906b1a98d0e2a07a").value()};
constexpr std::string_view k_src_Maps__Ulasem_kmp[]{"Maps/ Ulasem.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Ulasem_kmp[]{oa::base::sha256::parse_hex(
    "dd0e75d45c956e28e73a4811a223be0c5cff1fe3d9ead254aa3b79e497031dd3").value()};
constexpr std::string_view k_src_Maps__Unholy_Purpose_kmp[]{"Maps/ Unholy Purpose.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Unholy_Purpose_kmp[]{oa::base::sha256::parse_hex(
    "0f343a50271f8ed8f036822355fbe4c21c41da74c32a9f414508b1616ee402f8").value()};
constexpr std::string_view k_src_Maps__Urban_Riverside_kmp[]{"Maps/ Urban Riverside.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Urban_Riverside_kmp[]{oa::base::sha256::parse_hex(
    "eda061a5007feb34856c9489b0296892fd72d1a7a5fc83e8ae9870d00e871f9d").value()};
constexpr std::string_view k_src_Maps__Valysia_City_kmp[]{"Maps/ Valysia City.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Valysia_City_kmp[]{oa::base::sha256::parse_hex(
    "87813325905dcf9e897246b06e523fb48a7770acd9c9d23cbd522859fb3ba4d2").value()};
constexpr std::string_view k_src_Maps__Verdun_Cliffs_kmp[]{"Maps/ Verdun Cliffs.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Verdun_Cliffs_kmp[]{oa::base::sha256::parse_hex(
    "19e8ade52f1eb6c9329703e85c92c12f2b78bc5c2e2be40e92eea6fd03cc7dae").value()};
constexpr std::string_view k_src_Maps__Volcanic_Isles_kmp[]{"Maps/ Volcanic Isles.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Volcanic_Isles_kmp[]{oa::base::sha256::parse_hex(
    "941ac22177c0c47c5d4e4d601323d2189db03e37e74954643b9865a8e02776bd").value()};
constexpr std::string_view k_src_Maps__Volcanic_Stone_kmp[]{"Maps/ Volcanic Stone.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Volcanic_Stone_kmp[]{oa::base::sha256::parse_hex(
    "84f700054c8b6ed61271815274118ffa62d338e9183770994481eeb9a5383ced").value()};
constexpr std::string_view k_src_Maps__Voyager_Isles_kmp[]{"Maps/ Voyager Isles.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Voyager_Isles_kmp[]{oa::base::sha256::parse_hex(
    "0f230d7ad66c3da93d7138aca5fef0b116c64b853408e8c8e487b1750bf6d350").value()};
constexpr std::string_view k_src_Maps__Walls_of_Carin_Vel_kmp[]{"Maps/ Walls of Carin Vel.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Walls_of_Carin_Vel_kmp[]{oa::base::sha256::parse_hex(
    "0ea47da35529de9e262ddabc9b409039b727540cc80254764cdc9c0afb7882ca").value()};
constexpr std::string_view k_src_Maps__Walls_of_Elam_kmp[]{"Maps/ Walls of Elam.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Walls_of_Elam_kmp[]{oa::base::sha256::parse_hex(
    "85656d063c381e3d6be835ad6b5c214146fa3f98f934965eb45329fac37244ae").value()};
constexpr std::string_view k_src_Maps__Waterworks_kmp[]{"Maps/ Waterworks.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Waterworks_kmp[]{oa::base::sha256::parse_hex(
    "f0c14a38862a29cf422de64cfbc38dddb1b5fc651adf1908b6bdf18bb7e62c1e").value()};
constexpr std::string_view k_src_Maps__Whispering_Wood_kmp[]{"Maps/ Whispering Wood.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Whispering_Wood_kmp[]{oa::base::sha256::parse_hex(
    "90b603bf391932327113f7fb700fd0bb62c95ed79e2733dc18788eb8ae59b44d").value()};
constexpr std::string_view k_src_Maps__Windswept_Isle_kmp[]{"Maps/ Windswept Isle.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Windswept_Isle_kmp[]{oa::base::sha256::parse_hex(
    "c5e43b9f19c4969a2383c10fa3d45633d7dfe630658f5999cf23dfebf9cbdeb2").value()};
constexpr std::string_view k_src_Maps__Worm_Wood_kmp[]{"Maps/ Worm Wood.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Worm_Wood_kmp[]{oa::base::sha256::parse_hex(
    "28bd3ed046bd833500630a7bafba5c15e4453f2f8d819a9978c217126bf81fc2").value()};
constexpr std::string_view k_src_Maps__Yew_Wood_kmp[]{"Maps/ Yew Wood.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Yew_Wood_kmp[]{oa::base::sha256::parse_hex(
    "089249e76a87f6dc87da71a53f20b793cf3663c8aedd7d3d4829fe680d97ed42").value()};
constexpr std::string_view k_src_Maps__Zhon_Highlands_kmp[]{"Maps/ Zhon Highlands.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Zhon_Highlands_kmp[]{oa::base::sha256::parse_hex(
    "267c11288857bd7a0763143561bba1f80e89739cd0323442009ac9f4e57c0574").value()};
constexpr std::string_view k_src_Maps__Zhorl_Valley_kmp[]{"Maps/ Zhorl Valley.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Zhorl_Valley_kmp[]{oa::base::sha256::parse_hex(
    "06c335da1d394914a810362d0645b80565fcbeaeef5c65b9632261add4654384").value()};
constexpr std::string_view k_src_Maps__Zirra_Channel_kmp[]{"Maps/ Zirra Channel.kmp"};
constexpr oa::base::sha256::Digest k_dig_Maps__Zirra_Channel_kmp[]{oa::base::sha256::parse_hex(
    "5ebeefd4e4ebc16ae26270dd83a3b888cb86dd7a20cbbe94c62b4b520ca63975").value()};
constexpr std::string_view k_src_Music_track1_wav[]{"Music/track1.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track1_wav[]{oa::base::sha256::parse_hex(
    "0bbae01ff34fafb692fc3252e1f76cf996cf1f2104cc49200ada896c1b33e481").value()};
constexpr std::string_view k_src_Music_track10_wav[]{"Music/track10.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track10_wav[]{oa::base::sha256::parse_hex(
    "8240893b7d9b8a1f5720419db2e627f048b26c08ce17d84bd0fbff6d3ada3b70").value()};
constexpr std::string_view k_src_Music_track11_wav[]{"Music/track11.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track11_wav[]{oa::base::sha256::parse_hex(
    "2cc0881d970ac0c12303da55f4c89a03a24f5cbba0f051b9a8ba4b636360b360").value()};
constexpr std::string_view k_src_Music_track12_wav[]{"Music/track12.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track12_wav[]{oa::base::sha256::parse_hex(
    "92df686852d0a489a2eddeef42fa888535d31e2a3cb4bfbc896aa1a16688d366").value()};
constexpr std::string_view k_src_Music_track13_wav[]{"Music/track13.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track13_wav[]{oa::base::sha256::parse_hex(
    "eb088716278b3d44ef299605a331772bdb5e3cf13441e0a3e68d576186e7d764").value()};
constexpr std::string_view k_src_Music_track14_wav[]{"Music/track14.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track14_wav[]{oa::base::sha256::parse_hex(
    "a2b84cb1db48d607bf9a561d4dcfc63833c8a8af125ad774d9843c74f0041652").value()};
constexpr std::string_view k_src_Music_track15_wav[]{"Music/track15.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track15_wav[]{oa::base::sha256::parse_hex(
    "db832c8338d042ac3f5b3f129bf62c3b7045393b78eee361b4d699a199d484ef").value()};
constexpr std::string_view k_src_Music_track16_wav[]{"Music/track16.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track16_wav[]{oa::base::sha256::parse_hex(
    "010fbdc4117e731ea8d34cd9a4f048dfb86b2b4164df5a1c4b53f9003638bd32").value()};
constexpr std::string_view k_src_Music_track17_wav[]{"Music/track17.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track17_wav[]{oa::base::sha256::parse_hex(
    "ae94e9a29d4aae253384c6f09622f819037256f76b0467d894c9d0a956688e81").value()};
constexpr std::string_view k_src_Music_track18_wav[]{"Music/track18.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track18_wav[]{oa::base::sha256::parse_hex(
    "264e0ab9f9c5473554ab050a91c2bf711456e46dd4d42709ab59cc13fa813327").value()};
constexpr std::string_view k_src_Music_track19_wav[]{"Music/track19.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track19_wav[]{oa::base::sha256::parse_hex(
    "471df96a8619096551901451ff4a0a3a271dae770a8d05998e9e0fa74b46bf13").value()};
constexpr std::string_view k_src_Music_track2_wav[]{"Music/track2.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track2_wav[]{oa::base::sha256::parse_hex(
    "587e3144e422815f2d187b6179597b99b1a867bacbf84339630ebdc6737d1ce0").value()};
constexpr std::string_view k_src_Music_track20_wav[]{"Music/track20.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track20_wav[]{oa::base::sha256::parse_hex(
    "fbf28f7611bf5fe93541a877a1ca7ef940719aadc2827c343631f03d67549764").value()};
constexpr std::string_view k_src_Music_track3_wav[]{"Music/track3.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track3_wav[]{oa::base::sha256::parse_hex(
    "a1fa9719180b200d8c6834e233aa1d3a9b294f0812f350d86140f94018e66613").value()};
constexpr std::string_view k_src_Music_track4_wav[]{"Music/track4.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track4_wav[]{oa::base::sha256::parse_hex(
    "53e76309d5cf85b7ec0db7f9be0894067f7bd8623fb6f74fcc1199a2652c81d2").value()};
constexpr std::string_view k_src_Music_track5_wav[]{"Music/track5.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track5_wav[]{oa::base::sha256::parse_hex(
    "e2204f3ea8da9dde7f7fb795a6439c7132b668c85b546e0cac2c0cb7a1f2edb7").value()};
constexpr std::string_view k_src_Music_track6_wav[]{"Music/track6.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track6_wav[]{oa::base::sha256::parse_hex(
    "def99c10b2dc7f9d48ba8dd3a180e35d8bd84244199e8157a1ba03b0ef60f3f3").value()};
constexpr std::string_view k_src_Music_track7_wav[]{"Music/track7.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track7_wav[]{oa::base::sha256::parse_hex(
    "7a269a45bf7ebafc1b8073806eaa5d101c7ca2da2e3bc0cc561e275aee005524").value()};
constexpr std::string_view k_src_Music_track8_wav[]{"Music/track8.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track8_wav[]{oa::base::sha256::parse_hex(
    "57be147894dfae4e8553b28bc7ba665f907b7e038eda977990d7e01f6adb8b29").value()};
constexpr std::string_view k_src_Music_track9_wav[]{"Music/track9.wav"};
constexpr oa::base::sha256::Digest k_dig_Music_track9_wav[]{oa::base::sha256::parse_hex(
    "dc6f1e1122eaba1db352aab4f041517c0f0da257c1b1e0bb298fb836c1b16ba0").value()};
constexpr std::string_view k_src_Movies_Aramon_bik[]{"Movies/Aramon.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Aramon_bik[]{oa::base::sha256::parse_hex(
    "5f98c0f270e26ea1fdc90b7f05ab97c70fb2f49ca06f819b9f94e01752765da1").value()};
constexpr std::string_view k_src_Movies_CREDITS_BIK[]{"Movies/CREDITS.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_CREDITS_BIK[]{oa::base::sha256::parse_hex(
    "effee2eec88f66b8f39162dff9689248639f94f2f76ec57786045af4b34a6721").value()};
constexpr std::string_view k_src_Movies_Creon_bik[]{"Movies/Creon.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Creon_bik[]{oa::base::sha256::parse_hex(
    "a73f16fb2e71f3c3276a38ed134c4970947d67e097bebf716b7d73adac7f7890").value()};
constexpr std::string_view k_src_Movies_Gui_GIRL4_BIK[]{"Movies/Gui/GIRL4.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_GIRL4_BIK[]{oa::base::sha256::parse_hex(
    "27eb456df4be22af6358907f4c048090c4e9295e64c36fbf09a25ff3505b62d2").value()};
constexpr std::string_view k_src_Movies_Gui_GIRL5_BIK[]{"Movies/Gui/GIRL5.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_GIRL5_BIK[]{oa::base::sha256::parse_hex(
    "dc8b142efc71190c3f1c860ff736af6ed7206c32ad584445342ce2871aab2363").value()};
constexpr std::string_view k_src_Movies_Gui_GIRL6_BIK[]{"Movies/Gui/GIRL6.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_GIRL6_BIK[]{oa::base::sha256::parse_hex(
    "355a0be22dcb53a2af8251d3b54ea780bec811c59d91cb97604b5b54069ed090").value()};
constexpr std::string_view k_src_Movies_Gui_GIRL7_BIK[]{"Movies/Gui/GIRL7.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_GIRL7_BIK[]{oa::base::sha256::parse_hex(
    "207fa7137cfd9875c342b255315347faabcef98fb2ef2785cc8f5bbd748e1b5e").value()};
constexpr std::string_view k_src_Movies_Gui_KNIGHT4_BIK[]{"Movies/Gui/KNIGHT4.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_KNIGHT4_BIK[]{oa::base::sha256::parse_hex(
    "e0c501ed2bf520c95df198aa9e9d4cfd3527aa818c8102357162ab8814da0062").value()};
constexpr std::string_view k_src_Movies_Gui_KNIGHT5_BIK[]{"Movies/Gui/KNIGHT5.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_KNIGHT5_BIK[]{oa::base::sha256::parse_hex(
    "6c752765c8449aff851b3e6bcfa104422adf460a4ac042c2e985d133de40a011").value()};
constexpr std::string_view k_src_Movies_Gui_KNIGHT6_BIK[]{"Movies/Gui/KNIGHT6.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_KNIGHT6_BIK[]{oa::base::sha256::parse_hex(
    "9b90eeefa619e034217d896202bbf3af6cd684438872fb8002537ff3faefafde").value()};
constexpr std::string_view k_src_Movies_Gui_KNIGHT7_BIK[]{"Movies/Gui/KNIGHT7.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_KNIGHT7_BIK[]{oa::base::sha256::parse_hex(
    "822d09a861efb24abc37d51076ec6bcc49daf9470df4fc512ded0df90cb6a95d").value()};
constexpr std::string_view k_src_Movies_Gui_Loadscreen_bik[]{"Movies/Gui/Loadscreen.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_Loadscreen_bik[]{oa::base::sha256::parse_hex(
    "03f86e84b4d2d61ac22d6003b6e04b9937d82e463891c6a446cf749f2fb0916c").value()};
constexpr std::string_view k_src_Movies_Gui_SNORT4_BIK[]{"Movies/Gui/SNORT4.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_SNORT4_BIK[]{oa::base::sha256::parse_hex(
    "4aa481417d7959f76bbd14a99c229d5690d42f9bc0c0071006800f097904b5c0").value()};
constexpr std::string_view k_src_Movies_Gui_SNORT5_BIK[]{"Movies/Gui/SNORT5.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_SNORT5_BIK[]{oa::base::sha256::parse_hex(
    "ee77193fc143828a3bbc0af723728e084c1b6bf4a8466d569a82bdfb3f176220").value()};
constexpr std::string_view k_src_Movies_Gui_SNORT6_BIK[]{"Movies/Gui/SNORT6.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_SNORT6_BIK[]{oa::base::sha256::parse_hex(
    "4aa481417d7959f76bbd14a99c229d5690d42f9bc0c0071006800f097904b5c0").value()};
constexpr std::string_view k_src_Movies_Gui_SNORT7_BIK[]{"Movies/Gui/SNORT7.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_SNORT7_BIK[]{oa::base::sha256::parse_hex(
    "4aa481417d7959f76bbd14a99c229d5690d42f9bc0c0071006800f097904b5c0").value()};
constexpr std::string_view k_src_Movies_Gui_machine4_bik[]{"Movies/Gui/machine4.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_machine4_bik[]{oa::base::sha256::parse_hex(
    "33afe50e5254759bdb53cf7b463240f6e65c4fd825a4acfc65f0eb28fbffc1a6").value()};
constexpr std::string_view k_src_Movies_Gui_machine5_bik[]{"Movies/Gui/machine5.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_machine5_bik[]{oa::base::sha256::parse_hex(
    "2ba2b68a9994792b47fc72c020b19432087b170ad316d572df84e7452b6d6b56").value()};
constexpr std::string_view k_src_Movies_Gui_machine6_bik[]{"Movies/Gui/machine6.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_machine6_bik[]{oa::base::sha256::parse_hex(
    "c3bd13e64478ff7527adbd644707eb81c4f34c875036213d08cbc9f31060284f").value()};
constexpr std::string_view k_src_Movies_Gui_machine7_bik[]{"Movies/Gui/machine7.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Gui_machine7_bik[]{oa::base::sha256::parse_hex(
    "de555da10cefce21d4505afda7ae579cd396e7103027a56e05f09993832b0367").value()};
constexpr std::string_view k_src_Movies_INTRO_BIK[]{"Movies/INTRO.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_INTRO_BIK[]{oa::base::sha256::parse_hex(
    "59c072673757206f0496a0cbb48bb3183b58735be973f5081bc4191bb3e8eb84").value()};
constexpr std::string_view k_src_Movies_LOGO_BIK[]{"Movies/LOGO.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_LOGO_BIK[]{oa::base::sha256::parse_hex(
    "91015387846bd9b6ddbadda9a4b660e06c7d05e1252e1bf29f330b89b2cbccc9").value()};
constexpr std::string_view k_src_Movies_PostTakCredits_bik[]{"Movies/PostTakCredits.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_PostTakCredits_bik[]{oa::base::sha256::parse_hex(
    "232f87a22bec6122a13c9cac9c56024df43fcd247d12ed4341e4773bda42adbe").value()};
constexpr std::string_view k_src_Movies_TakMission01_mt_bik[]{"Movies/TakMission01_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_TakMission01_mt_bik[]{oa::base::sha256::parse_hex(
    "a5ae5c29b3ee46c2ce90abe38f13e723e0ad83043f9cb49fcb3cbffd1113c23c").value()};
constexpr std::string_view k_src_Movies_TakMission19_ph_bik[]{"Movies/TakMission19_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_TakMission19_ph_bik[]{oa::base::sha256::parse_hex(
    "5bdb4bccdd448f7385b64d38b634e8b02b26227f5752b7c4fd6a0b291ef333cf").value()};
constexpr std::string_view k_src_Movies_TakMission34_mt_bik[]{"Movies/TakMission34_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_TakMission34_mt_bik[]{oa::base::sha256::parse_hex(
    "86a26d6223f5eb0569d761dcbb446fa592cee230c8252f5f768fbaa51b629723").value()};
constexpr std::string_view k_src_Movies_Takx01_dh_bik[]{"Movies/Takx01_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx01_dh_bik[]{oa::base::sha256::parse_hex(
    "8fdb2b2d77eb56de9ed2d05604c85c044b6d7c814d04a262bab0c8eeb04cdf76").value()};
constexpr std::string_view k_src_Movies_Takx02_ph_bik[]{"Movies/Takx02_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx02_ph_bik[]{oa::base::sha256::parse_hex(
    "0f4e757ddb508305165a09ebedeb7c853226a1b4317eed491c96c171791089b7").value()};
constexpr std::string_view k_src_Movies_Takx03_ph_bik[]{"Movies/Takx03_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx03_ph_bik[]{oa::base::sha256::parse_hex(
    "cd503994e2285139127324df4ce152852e945da6a7d8b61ff181e7e7f75bbc22").value()};
constexpr std::string_view k_src_Movies_Takx04_ph_bik[]{"Movies/Takx04_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx04_ph_bik[]{oa::base::sha256::parse_hex(
    "32d0d5772e65a5dcd8b24a8e2bad5c140146fc45852549dd04d71d6c3657b31c").value()};
constexpr std::string_view k_src_Movies_Takx05_ph_bik[]{"Movies/Takx05_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx05_ph_bik[]{oa::base::sha256::parse_hex(
    "0c0058ebdd1411f5546d94332b7327bdebc63b3ea043a463e20934d428a6d758").value()};
constexpr std::string_view k_src_Movies_Takx06_dh_bik[]{"Movies/Takx06_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx06_dh_bik[]{oa::base::sha256::parse_hex(
    "71f2de908d3bf3706c58786a457b6c985f228dd038971a32ba1314f2da2377ab").value()};
constexpr std::string_view k_src_Movies_Takx07_ph_bik[]{"Movies/Takx07_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx07_ph_bik[]{oa::base::sha256::parse_hex(
    "8d1adbeb16f45cb313da6647fc9b3003630b144cf294588f0d1357f03da244d7").value()};
constexpr std::string_view k_src_Movies_Takx08_ph_bik[]{"Movies/Takx08_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx08_ph_bik[]{oa::base::sha256::parse_hex(
    "ab7f28d9fae99c1d95a17d3b907f4f9083431071ced082cde676d1401d87eb0f").value()};
constexpr std::string_view k_src_Movies_Takx09_mt_bik[]{"Movies/Takx09_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx09_mt_bik[]{oa::base::sha256::parse_hex(
    "53301c7822d08d456537054c542254cee97ad564867ce830835108816190d741").value()};
constexpr std::string_view k_src_Movies_Takx10_mt_bik[]{"Movies/Takx10_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx10_mt_bik[]{oa::base::sha256::parse_hex(
    "11d0482c25b65599fd4dba01f26ff0dc6949a37908b7d4d7cac7be8b94429e42").value()};
constexpr std::string_view k_src_Movies_Takx11_mt_bik[]{"Movies/Takx11_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx11_mt_bik[]{oa::base::sha256::parse_hex(
    "1d038cbe32fdc7c42dab917fc0b3c7bc2edf8f39d41db3933ea095a637a86677").value()};
constexpr std::string_view k_src_Movies_Takx12_mt_bik[]{"Movies/Takx12_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx12_mt_bik[]{oa::base::sha256::parse_hex(
    "507c0c49ea9834538033f9eb479f25feeb96695d7201296c9fb8320fe70f3950").value()};
constexpr std::string_view k_src_Movies_Takx13_mt_bik[]{"Movies/Takx13_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx13_mt_bik[]{oa::base::sha256::parse_hex(
    "7a03a1ec51e9cd0ef92a3931ec3a6b9ed9686273f8a79138d3e6a5803fb1e495").value()};
constexpr std::string_view k_src_Movies_Takx14_mt_bik[]{"Movies/Takx14_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx14_mt_bik[]{oa::base::sha256::parse_hex(
    "6c97c5aa7c076cd195b1b26f0c4b483aaf54beda185671d88b7ebd5f02ee6adc").value()};
constexpr std::string_view k_src_Movies_Takx15_dh_bik[]{"Movies/Takx15_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx15_dh_bik[]{oa::base::sha256::parse_hex(
    "2e1e41ae0d07991f79832db42cce38e177cc59f92f493ff847c2571a13277805").value()};
constexpr std::string_view k_src_Movies_Takx16_mt_bik[]{"Movies/Takx16_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx16_mt_bik[]{oa::base::sha256::parse_hex(
    "6ca0d65175dc827bda98ede941b1a1688adcc4a80e72a6ebe112502d7252f26d").value()};
constexpr std::string_view k_src_Movies_Takx17_ph_bik[]{"Movies/Takx17_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx17_ph_bik[]{oa::base::sha256::parse_hex(
    "c68d0d374be2aa0d58bfee758017734a23af600d66fd1a3337f9cc97cd2ee410").value()};
constexpr std::string_view k_src_Movies_Takx18_ph_bik[]{"Movies/Takx18_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx18_ph_bik[]{oa::base::sha256::parse_hex(
    "8729feca33aa33539760320b3c46703fe751d24c113f5ebcb41b71677b06af46").value()};
constexpr std::string_view k_src_Movies_Takx19_dh_bik[]{"Movies/Takx19_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx19_dh_bik[]{oa::base::sha256::parse_hex(
    "b9b294f14ff79c756470834c2f08cc1ec0035e4e0afdaef9cccd7c9508ed215c").value()};
constexpr std::string_view k_src_Movies_Takx20_dh_bik[]{"Movies/Takx20_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx20_dh_bik[]{oa::base::sha256::parse_hex(
    "c1e89aa579357525f103a612967f83bead7d4ba0de6892fa7f98de29997ba4f3").value()};
constexpr std::string_view k_src_Movies_Takx21_dh_bik[]{"Movies/Takx21_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx21_dh_bik[]{oa::base::sha256::parse_hex(
    "4ae11f72896c574ae1655b86da5c0aa9e14c3fab339eccfcb28ccc26de0be39f").value()};
constexpr std::string_view k_src_Movies_Takx22_mt_bik[]{"Movies/Takx22_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx22_mt_bik[]{oa::base::sha256::parse_hex(
    "bfd00c4026a807cdc9dc9e6de78f4ac7c8e8c5762b1c4051516922d74e1385e3").value()};
constexpr std::string_view k_src_Movies_Takx23_ph_bik[]{"Movies/Takx23_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx23_ph_bik[]{oa::base::sha256::parse_hex(
    "fde38e01ec2fb032f9dbfcac8ac22dada8df57fbbaf692a6c6c4235eb3f048f1").value()};
constexpr std::string_view k_src_Movies_Takx24_mt_bik[]{"Movies/Takx24_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx24_mt_bik[]{oa::base::sha256::parse_hex(
    "1b1071202d820952d846d32de60b65e60604a57da989ae4c02d6009751e52ae2").value()};
constexpr std::string_view k_src_Movies_Takx25_dh_bik[]{"Movies/Takx25_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Takx25_dh_bik[]{oa::base::sha256::parse_hex(
    "f27dfe5489477eaa228c6f950269da47681c2c3444aaea1c2c43a1a32141cbd5").value()};
constexpr std::string_view k_src_Movies_Taros_bik[]{"Movies/Taros.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Taros_bik[]{oa::base::sha256::parse_hex(
    "103140520c2cf526538731ba8dc44ca8b80cdcc9cb56c2f6ca7eb40536b3ac40").value()};
constexpr std::string_view k_src_Movies_VICTORY_BIK[]{"Movies/VICTORY.BIK"};
constexpr oa::base::sha256::Digest k_dig_Movies_VICTORY_BIK[]{oa::base::sha256::parse_hex(
    "cb273cd3dbbabc35e9be47b41c21fdf26203c9c198db82779b72273cc7f0d3f9").value()};
constexpr std::string_view k_src_Movies_Veruna_bik[]{"Movies/Veruna.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Veruna_bik[]{oa::base::sha256::parse_hex(
    "be0a7c25009a7f24430cd57905834618cc5b7ec4f2c11a0c1c3fcbb9f09c5be5").value()};
constexpr std::string_view k_src_Movies_Zhon_bik[]{"Movies/Zhon.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_Zhon_bik[]{oa::base::sha256::parse_hex(
    "feda1e5c1397f1f35f810c9056d352c738ca157cb6b4819d7c2b6eba211f14ce").value()};
constexpr std::string_view k_src_Movies_posttakmission24_mt_bik[]{"Movies/posttakmission24_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_posttakmission24_mt_bik[]{oa::base::sha256::parse_hex(
    "633901ba223c3332ea3a211b6c607b80587a2bf7d7aa01049300905b7f3f9043").value()};
constexpr std::string_view k_src_Movies_takmission02_mt_bik[]{"Movies/takmission02_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission02_mt_bik[]{oa::base::sha256::parse_hex(
    "bb5dbcc3f32f102907373c0ce80057f0397bbdf482c89291baf2886317c9d282").value()};
constexpr std::string_view k_src_Movies_takmission03_mt_bik[]{"Movies/takmission03_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission03_mt_bik[]{oa::base::sha256::parse_hex(
    "8a44cd8b171b5de28104742155ac37360be5726f374afbec5c4600c89ee83784").value()};
constexpr std::string_view k_src_Movies_takmission04_ph_bik[]{"Movies/takmission04_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission04_ph_bik[]{oa::base::sha256::parse_hex(
    "ab210e41f91745382e3dfb4fd4988456099937e4d8f27890cd6933c6947a18f6").value()};
constexpr std::string_view k_src_Movies_takmission05_dh_bik[]{"Movies/takmission05_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission05_dh_bik[]{oa::base::sha256::parse_hex(
    "e9f488be047da988273e803069811c379dd20b059458f04acdf5ffa507891ddc").value()};
constexpr std::string_view k_src_Movies_takmission06_ph_bik[]{"Movies/takmission06_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission06_ph_bik[]{oa::base::sha256::parse_hex(
    "718a8858d49dead2ba2e70812bf3e03d57a7e9f0740f405bca5c1a8827c7b14b").value()};
constexpr std::string_view k_src_Movies_takmission07_ph_bik[]{"Movies/takmission07_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission07_ph_bik[]{oa::base::sha256::parse_hex(
    "bc8eed6fda970f4b2b60cb62cc6330b3517ad3ae27f11b6a98a2a02b869c2070").value()};
constexpr std::string_view k_src_Movies_takmission08_dh_bik[]{"Movies/takmission08_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission08_dh_bik[]{oa::base::sha256::parse_hex(
    "f6b3abb8ed8e02c014ae81108ca9fb5b2530bc03bdf786ed8906f63b837f38c9").value()};
constexpr std::string_view k_src_Movies_takmission09_dh_bik[]{"Movies/takmission09_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission09_dh_bik[]{oa::base::sha256::parse_hex(
    "2f4a8dde39479b646f4bc3a1f2d8e42a9bd8dedd5203b5adfaae388d194b60b9").value()};
constexpr std::string_view k_src_Movies_takmission10_dh_bik[]{"Movies/takmission10_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission10_dh_bik[]{oa::base::sha256::parse_hex(
    "935e1708323a493e4a27e4b8dcd634ad55bebc93634403942cfae912e34eeead").value()};
constexpr std::string_view k_src_Movies_takmission11_dh_bik[]{"Movies/takmission11_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission11_dh_bik[]{oa::base::sha256::parse_hex(
    "15fe8194ed0c9f621f7a486ae88b5685a56df6327ce192d9e48af9affd8dfac9").value()};
constexpr std::string_view k_src_Movies_takmission12_mt_bik[]{"Movies/takmission12_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission12_mt_bik[]{oa::base::sha256::parse_hex(
    "b79b3d9afbd7173b131e3a48c669e0d054b95416495be2ea29ded71e59f9fb63").value()};
constexpr std::string_view k_src_Movies_takmission13_ph_bik[]{"Movies/takmission13_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission13_ph_bik[]{oa::base::sha256::parse_hex(
    "605fe526e8730271bd60d776f9b19f56a42e677c081b28bef99c1d5923519466").value()};
constexpr std::string_view k_src_Movies_takmission14_ph_bik[]{"Movies/takmission14_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission14_ph_bik[]{oa::base::sha256::parse_hex(
    "7f3f3651cb9c69de3bb5a8cb639d4ba78ce4f811317879d2570d93aa2b8ac067").value()};
constexpr std::string_view k_src_Movies_takmission15_ph_bik[]{"Movies/takmission15_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission15_ph_bik[]{oa::base::sha256::parse_hex(
    "aac86ef71c5da80c8665b3d58b03a38419cfe2dc433df677162980fad28e732d").value()};
constexpr std::string_view k_src_Movies_takmission16_mt_bik[]{"Movies/takmission16_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission16_mt_bik[]{oa::base::sha256::parse_hex(
    "7a5f5135640499143395610ccd2f44272e740af1313573ae0cc8a49503525dee").value()};
constexpr std::string_view k_src_Movies_takmission17_mt_bik[]{"Movies/takmission17_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission17_mt_bik[]{oa::base::sha256::parse_hex(
    "1057fe38f0fddb8d739c9f94fa1bebdafe6e9b20dc7c5c34563b1ef5507f0a9a").value()};
constexpr std::string_view k_src_Movies_takmission18_ph_bik[]{"Movies/takmission18_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission18_ph_bik[]{oa::base::sha256::parse_hex(
    "f1c9b78960ff7885a44af42dbc88d1149e2454df07d5c40d1f671c4b1b972342").value()};
constexpr std::string_view k_src_Movies_takmission20_ph_bik[]{"Movies/takmission20_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission20_ph_bik[]{oa::base::sha256::parse_hex(
    "9af2fecc757d9f648d715dbf78ad860a51496d2fde28ca80a5789effba8cf3a6").value()};
constexpr std::string_view k_src_Movies_takmission21_ph_bik[]{"Movies/takmission21_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission21_ph_bik[]{oa::base::sha256::parse_hex(
    "c8d72ad23830a435357116eaedada81955de28b2c54bc1818ac1c04d7a79b7af").value()};
constexpr std::string_view k_src_Movies_takmission22_ph_bik[]{"Movies/takmission22_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission22_ph_bik[]{oa::base::sha256::parse_hex(
    "37237cebb2ef4b0e2c442b8b36a44faf6315e46e0cdffd86bd276fc20534aac3").value()};
constexpr std::string_view k_src_Movies_takmission23_ph_bik[]{"Movies/takmission23_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission23_ph_bik[]{oa::base::sha256::parse_hex(
    "cf38dbc8e4d467f48bc23e79f3f39d00dda1608f8210d6a803f2da86f96ab754").value()};
constexpr std::string_view k_src_Movies_takmission24_mt_bik[]{"Movies/takmission24_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission24_mt_bik[]{oa::base::sha256::parse_hex(
    "7fa6f9fc2540dd5693f5baa41b3f8ff000264f6c00756cb4f571932ede52eaa2").value()};
constexpr std::string_view k_src_Movies_takmission25_dh_bik[]{"Movies/takmission25_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission25_dh_bik[]{oa::base::sha256::parse_hex(
    "9e8c33f2280dc29cbc441516d9bd2d090bdb0ac5a648955f23fb9f3d47a7cb9f").value()};
constexpr std::string_view k_src_Movies_takmission26_dh_bik[]{"Movies/takmission26_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission26_dh_bik[]{oa::base::sha256::parse_hex(
    "1c5c07b2125e7c23f81be683061df7ca2e6316ab60ce8dcd4f8ef4f56f8b66cb").value()};
constexpr std::string_view k_src_Movies_takmission27_mt_bik[]{"Movies/takmission27_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission27_mt_bik[]{oa::base::sha256::parse_hex(
    "b29cfbb940376c39904c84670fb9e35f6783607ae0535c6e09af0dac2f055585").value()};
constexpr std::string_view k_src_Movies_takmission28_dh_bik[]{"Movies/takmission28_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission28_dh_bik[]{oa::base::sha256::parse_hex(
    "1cddddf1c292d713c2ba0aceeab91732e9d68f474928a33c4acea6fd2c6d8f75").value()};
constexpr std::string_view k_src_Movies_takmission29_dh_bik[]{"Movies/takmission29_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission29_dh_bik[]{oa::base::sha256::parse_hex(
    "87059524e208ca75293ed59dc4c7713cce1ce43a27af998489932cace0d2a121").value()};
constexpr std::string_view k_src_Movies_takmission30_dh_bik[]{"Movies/takmission30_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission30_dh_bik[]{oa::base::sha256::parse_hex(
    "a7d0fca11ad9a7ba286e1dee0a31811b846c2a1c371ae687bab9d94f51120bfa").value()};
constexpr std::string_view k_src_Movies_takmission31_dh_bik[]{"Movies/takmission31_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission31_dh_bik[]{oa::base::sha256::parse_hex(
    "dd0921924ae5cbb5862be5ac24a2d3d54762b84d7f123681ace536c2149773fa").value()};
constexpr std::string_view k_src_Movies_takmission32_mt_bik[]{"Movies/takmission32_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission32_mt_bik[]{oa::base::sha256::parse_hex(
    "9e9b6a39c31e28a2dfdd13c4f6a282c273ba931c4148f1ff7e3e43c227b5c2ba").value()};
constexpr std::string_view k_src_Movies_takmission33_mt_bik[]{"Movies/takmission33_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission33_mt_bik[]{oa::base::sha256::parse_hex(
    "3bfee7129f3cb8e69e54d58447d40b42adbf53f09205127524b531d0c2ef5f98").value()};
constexpr std::string_view k_src_Movies_takmission35_mt_bik[]{"Movies/takmission35_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission35_mt_bik[]{oa::base::sha256::parse_hex(
    "eca465cf07a93943b45f5b1d571d0cd8bc0576f81b26265a8a9a3233b91a2731").value()};
constexpr std::string_view k_src_Movies_takmission36_mt_bik[]{"Movies/takmission36_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission36_mt_bik[]{oa::base::sha256::parse_hex(
    "aff941ce2bf57a5f41d00eb5ec7fe47ff04b486b1fded015d8955fc6e9c595ce").value()};
constexpr std::string_view k_src_Movies_takmission37_mt_bik[]{"Movies/takmission37_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission37_mt_bik[]{oa::base::sha256::parse_hex(
    "b8048ec2c256284cfb070d8e7268075013902f0861ebe573d3e7d9c0e5b7f713").value()};
constexpr std::string_view k_src_Movies_takmission38_mt_bik[]{"Movies/takmission38_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission38_mt_bik[]{oa::base::sha256::parse_hex(
    "32c1cf243e4114c842e1710513ef82a1434b2b87ad6fc3369c77dbee7a5aad4c").value()};
constexpr std::string_view k_src_Movies_takmission39_mt_bik[]{"Movies/takmission39_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission39_mt_bik[]{oa::base::sha256::parse_hex(
    "305d943108ca1e76c0b286a47ebb7ecab7190a6f834afb90d971685f96d66cf9").value()};
constexpr std::string_view k_src_Movies_takmission39a_mt_bik[]{"Movies/takmission39a_mt.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission39a_mt_bik[]{oa::base::sha256::parse_hex(
    "11c2fb766865af22ccba52cc5d3e181b24820bf47b478db8f65217624407078f").value()};
constexpr std::string_view k_src_Movies_takmission40_dh_bik[]{"Movies/takmission40_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission40_dh_bik[]{oa::base::sha256::parse_hex(
    "c31b671d9b3391a1d644c1585960e50e8ac868b0c3c315c583f94c10be0c772e").value()};
constexpr std::string_view k_src_Movies_takmission41_dh_bik[]{"Movies/takmission41_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission41_dh_bik[]{oa::base::sha256::parse_hex(
    "e869bf013be02d5142765b0ee0997a641bcfd948a0e1b2eee81d728b39133546").value()};
constexpr std::string_view k_src_Movies_takmission42_dh_bik[]{"Movies/takmission42_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission42_dh_bik[]{oa::base::sha256::parse_hex(
    "dc61a8a1e7683ac2107c7a58b0fe63cd9bf4971a3738d147c2f0e10a5cfb34e5").value()};
constexpr std::string_view k_src_Movies_takmission43_ph_bik[]{"Movies/takmission43_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission43_ph_bik[]{oa::base::sha256::parse_hex(
    "c218bac7fbdf259a8aea2231f03a21e9a3db4948cbbd6b6160aee308a0d6f9d3").value()};
constexpr std::string_view k_src_Movies_takmission44_dh_bik[]{"Movies/takmission44_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission44_dh_bik[]{oa::base::sha256::parse_hex(
    "51afafe8e7d3623541c9572978df476dff2db77438b4409e792160d2923e0a5c").value()};
constexpr std::string_view k_src_Movies_takmission45_ph_bik[]{"Movies/takmission45_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission45_ph_bik[]{oa::base::sha256::parse_hex(
    "8b80f8361ec5be410eeaaffcc67737ac0e490a8442cb84969a830d59b0004e5b").value()};
constexpr std::string_view k_src_Movies_takmission46_dh_bik[]{"Movies/takmission46_dh.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission46_dh_bik[]{oa::base::sha256::parse_hex(
    "4d7ec14469893f3872992a06584c89e17859201b03a1573ebb0e5209067e3360").value()};
constexpr std::string_view k_src_Movies_takmission47_ph_bik[]{"Movies/takmission47_ph.bik"};
constexpr oa::base::sha256::Digest k_dig_Movies_takmission47_ph_bik[]{oa::base::sha256::parse_hex(
    "72a2060d8d37ff828378f04469c6657f46fa36c72a4843328a4f2db5abe09d10").value()};
constexpr ContentFile k_files_kingdoms[]{
    ContentFile{"boneyards.hpi", k_src_boneyards_hpi, 460225, k_dig_boneyards_hpi},
    ContentFile{"boneyards2.hpi", k_src_boneyards2_hpi, 48535, k_dig_boneyards2_hpi},
    ContentFile{"data.hpi", k_src_data_hpi, 51735874, k_dig_data_hpi},
    ContentFile{"english.hpi", k_src_english_hpi, 5124645, k_dig_english_hpi},
    ContentFile{"Jersey.hpi", k_src_Jersey_hpi, 67469, k_dig_Jersey_hpi},
    ContentFile{"maps.hpi", k_src_maps_hpi, 3329064, k_dig_maps_hpi},
    ContentFile{"meta.hpi", k_src_meta_hpi, 2105720, k_dig_meta_hpi},
    ContentFile{"missions.hpi", k_src_missions_hpi, 4894384, k_dig_missions_hpi},
    ContentFile{"sections.hpi", k_src_sections_hpi, 28582128, k_dig_sections_hpi},
    ContentFile{"terrain.hpi", k_src_terrain_hpi, 132242429, k_dig_terrain_hpi},
    ContentFile{"V2Rocket.hpi", k_src_V2Rocket_hpi, 486289, k_dig_V2Rocket_hpi},
    ContentFile{"V3Rocket.hpi", k_src_V3Rocket_hpi, 2735599, k_dig_V3Rocket_hpi},
    ContentFile{"Startup.tdf", k_src_Startup_tdf, 1478, k_dig_Startup_tdf},
    ContentFile{"Keys.TDF", k_src_Keys_TDF, 9339, k_dig_Keys_TDF},
    ContentFile{"00000407.256", k_src_00000407_256, 34508, k_dig_00000407_256},
    ContentFile{"00000409.256", k_src_00000409_256, 34508, k_dig_00000409_256},
    ContentFile{"0000040a.256", k_src_0000040a_256, 34508, k_dig_0000040a_256},
    ContentFile{"0000040c.256", k_src_0000040c_256, 34508, k_dig_0000040c_256},
    ContentFile{"00000410.256", k_src_00000410_256, 34508, k_dig_00000410_256},
    ContentFile{"kingdoms.esk", k_src_kingdoms_esk, 321, k_dig_kingdoms_esk},
    ContentFile{"Kingdoms.key", k_src_Kingdoms_key, 422, k_dig_Kingdoms_key},
    ContentFile{"kingdoms.mmz", k_src_kingdoms_mmz, 5288, k_dig_kingdoms_mmz},
    ContentFile{"KINGDOMS.ID", k_src_KINGDOMS_ID, 99, k_dig_KINGDOMS_ID},
    ContentFile{"Maps/ Adamantine Gate.kmp", k_src_Maps__Adamantine_Gate_kmp, 144114, k_dig_Maps__Adamantine_Gate_kmp},
    ContentFile{"Maps/ Aibel's Seaport.kmp", k_src_Maps__Aibel_s_Seaport_kmp, 84036, k_dig_Maps__Aibel_s_Seaport_kmp},
    ContentFile{"Maps/ Alchemist Glen.kmp", k_src_Maps__Alchemist_Glen_kmp, 109798, k_dig_Maps__Alchemist_Glen_kmp},
    ContentFile{"Maps/ Arches of Zhon.kmp", k_src_Maps__Arches_of_Zhon_kmp, 86410, k_dig_Maps__Arches_of_Zhon_kmp},
    ContentFile{"Maps/ Barb Coast.kmp", k_src_Maps__Barb_Coast_kmp, 89812, k_dig_Maps__Barb_Coast_kmp},
    ContentFile{"Maps/ Bay of Mist.kmp", k_src_Maps__Bay_of_Mist_kmp, 113401, k_dig_Maps__Bay_of_Mist_kmp},
    ContentFile{"Maps/ Bell Toll.kmp", k_src_Maps__Bell_Toll_kmp, 171099, k_dig_Maps__Bell_Toll_kmp},
    ContentFile{"Maps/ Black Forest.kmp", k_src_Maps__Black_Forest_kmp, 103939, k_dig_Maps__Black_Forest_kmp},
    ContentFile{"Maps/ Blood Feud.kmp", k_src_Maps__Blood_Feud_kmp, 173752, k_dig_Maps__Blood_Feud_kmp},
    ContentFile{"Maps/ Brandon's Woods.kmp", k_src_Maps__Brandon_s_Woods_kmp, 43140, k_dig_Maps__Brandon_s_Woods_kmp},
    ContentFile{"Maps/ Burial Mound.kmp", k_src_Maps__Burial_Mound_kmp, 139112, k_dig_Maps__Burial_Mound_kmp},
    ContentFile{"Maps/ Caer Conlin.kmp", k_src_Maps__Caer_Conlin_kmp, 141551, k_dig_Maps__Caer_Conlin_kmp},
    ContentFile{"Maps/ Canal Crossing.kmp", k_src_Maps__Canal_Crossing_kmp, 117677, k_dig_Maps__Canal_Crossing_kmp},
    ContentFile{"Maps/ Canal Walls.kmp", k_src_Maps__Canal_Walls_kmp, 110144, k_dig_Maps__Canal_Walls_kmp},
    ContentFile{"Maps/ Cauldron Waters.kmp", k_src_Maps__Cauldron_Waters_kmp, 119189, k_dig_Maps__Cauldron_Waters_kmp},
    ContentFile{"Maps/ Clan Village.kmp", k_src_Maps__Clan_Village_kmp, 159696, k_dig_Maps__Clan_Village_kmp},
    ContentFile{"Maps/ Crab Cove.kmp", k_src_Maps__Crab_Cove_kmp, 121324, k_dig_Maps__Crab_Cove_kmp},
    ContentFile{"Maps/ Crash Barrens.kmp", k_src_Maps__Crash_Barrens_kmp, 36419, k_dig_Maps__Crash_Barrens_kmp},
    ContentFile{"Maps/ Crossings.kmp", k_src_Maps__Crossings_kmp, 142049, k_dig_Maps__Crossings_kmp},
    ContentFile{"Maps/ Cursed Temple.kmp", k_src_Maps__Cursed_Temple_kmp, 32364, k_dig_Maps__Cursed_Temple_kmp},
    ContentFile{"Maps/ Dan'gel Ravine.kmp", k_src_Maps__Dan_gel_Ravine_kmp, 76510, k_dig_Maps__Dan_gel_Ravine_kmp},
    ContentFile{"Maps/ Dancing River.kmp", k_src_Maps__Dancing_River_kmp, 156944, k_dig_Maps__Dancing_River_kmp},
    ContentFile{"Maps/ Drake Point.kmp", k_src_Maps__Drake_Point_kmp, 69467, k_dig_Maps__Drake_Point_kmp},
    ContentFile{"Maps/ Dreadrock Canal.kmp", k_src_Maps__Dreadrock_Canal_kmp, 120811, k_dig_Maps__Dreadrock_Canal_kmp},
    ContentFile{"Maps/ Drialia's Cliffs.kmp", k_src_Maps__Drialia_s_Cliffs_kmp, 102587, k_dig_Maps__Drialia_s_Cliffs_kmp},
    ContentFile{"Maps/ Dry Ring.kmp", k_src_Maps__Dry_Ring_kmp, 117412, k_dig_Maps__Dry_Ring_kmp},
    ContentFile{"Maps/ East Kaluen.kmp", k_src_Maps__East_Kaluen_kmp, 152535, k_dig_Maps__East_Kaluen_kmp},
    ContentFile{"Maps/ Edmont's Field.kmp", k_src_Maps__Edmont_s_Field_kmp, 97629, k_dig_Maps__Edmont_s_Field_kmp},
    ContentFile{"Maps/ Endocott Isle.kmp", k_src_Maps__Endocott_Isle_kmp, 92329, k_dig_Maps__Endocott_Isle_kmp},
    ContentFile{"Maps/ Ensign's Lament.kmp", k_src_Maps__Ensign_s_Lament_kmp, 137386, k_dig_Maps__Ensign_s_Lament_kmp},
    ContentFile{"Maps/ Evergreen Ridge.kmp", k_src_Maps__Evergreen_Ridge_kmp, 152906, k_dig_Maps__Evergreen_Ridge_kmp},
    ContentFile{"Maps/ Extinct Volcano.kmp", k_src_Maps__Extinct_Volcano_kmp, 98522, k_dig_Maps__Extinct_Volcano_kmp},
    ContentFile{"Maps/ Fallow Fields.kmp", k_src_Maps__Fallow_Fields_kmp, 111675, k_dig_Maps__Fallow_Fields_kmp},
    ContentFile{"Maps/ Fel Doom.kmp", k_src_Maps__Fel_Doom_kmp, 111241, k_dig_Maps__Fel_Doom_kmp},
    ContentFile{"Maps/ Fey Citadel.kmp", k_src_Maps__Fey_Citadel_kmp, 99396, k_dig_Maps__Fey_Citadel_kmp},
    ContentFile{"Maps/ Field of Dasanko.kmp", k_src_Maps__Field_of_Dasanko_kmp, 84448, k_dig_Maps__Field_of_Dasanko_kmp},
    ContentFile{"Maps/ Fire Ant Field.kmp", k_src_Maps__Fire_Ant_Field_kmp, 70900, k_dig_Maps__Fire_Ant_Field_kmp},
    ContentFile{"Maps/ Fossil Cleft.kmp", k_src_Maps__Fossil_Cleft_kmp, 128922, k_dig_Maps__Fossil_Cleft_kmp},
    ContentFile{"Maps/ Fountainhead.kmp", k_src_Maps__Fountainhead_kmp, 146851, k_dig_Maps__Fountainhead_kmp},
    ContentFile{"Maps/ Four Barracks.kmp", k_src_Maps__Four_Barracks_kmp, 118809, k_dig_Maps__Four_Barracks_kmp},
    ContentFile{"Maps/ Gaerion Wood.kmp", k_src_Maps__Gaerion_Wood_kmp, 99682, k_dig_Maps__Gaerion_Wood_kmp},
    ContentFile{"Maps/ Ghost Shipping.kmp", k_src_Maps__Ghost_Shipping_kmp, 51485, k_dig_Maps__Ghost_Shipping_kmp},
    ContentFile{"Maps/ Green Island.kmp", k_src_Maps__Green_Island_kmp, 106758, k_dig_Maps__Green_Island_kmp},
    ContentFile{"Maps/ Greenstone Point.kmp", k_src_Maps__Greenstone_Point_kmp, 103658, k_dig_Maps__Greenstone_Point_kmp},
    ContentFile{"Maps/ Greenwater.kmp", k_src_Maps__Greenwater_kmp, 111668, k_dig_Maps__Greenwater_kmp},
    ContentFile{"Maps/ Grimm Farms.kmp", k_src_Maps__Grimm_Farms_kmp, 134332, k_dig_Maps__Grimm_Farms_kmp},
    ContentFile{"Maps/ Hall of Heroes.kmp", k_src_Maps__Hall_of_Heroes_kmp, 137533, k_dig_Maps__Hall_of_Heroes_kmp},
    ContentFile{"Maps/ Hallowed River.kmp", k_src_Maps__Hallowed_River_kmp, 60781, k_dig_Maps__Hallowed_River_kmp},
    ContentFile{"Maps/ Hanging Gardens.kmp", k_src_Maps__Hanging_Gardens_kmp, 58288, k_dig_Maps__Hanging_Gardens_kmp},
    ContentFile{"Maps/ Harsh Dunes.kmp", k_src_Maps__Harsh_Dunes_kmp, 78970, k_dig_Maps__Harsh_Dunes_kmp},
    ContentFile{"Maps/ Hedgemaze.kmp", k_src_Maps__Hedgemaze_kmp, 131480, k_dig_Maps__Hedgemaze_kmp},
    ContentFile{"Maps/ Highland Village.kmp", k_src_Maps__Highland_Village_kmp, 42278, k_dig_Maps__Highland_Village_kmp},
    ContentFile{"Maps/ Hillspire Vista.kmp", k_src_Maps__Hillspire_Vista_kmp, 141102, k_dig_Maps__Hillspire_Vista_kmp},
    ContentFile{"Maps/ Human Menagerie.kmp", k_src_Maps__Human_Menagerie_kmp, 76259, k_dig_Maps__Human_Menagerie_kmp},
    ContentFile{"Maps/ Icy Peaks.kmp", k_src_Maps__Icy_Peaks_kmp, 168762, k_dig_Maps__Icy_Peaks_kmp},
    ContentFile{"Maps/ Ihom Coast.kmp", k_src_Maps__Ihom_Coast_kmp, 131911, k_dig_Maps__Ihom_Coast_kmp},
    ContentFile{"Maps/ Ill Fens.kmp", k_src_Maps__Ill_Fens_kmp, 85230, k_dig_Maps__Ill_Fens_kmp},
    ContentFile{"Maps/ Inclined Forest.kmp", k_src_Maps__Inclined_Forest_kmp, 132863, k_dig_Maps__Inclined_Forest_kmp},
    ContentFile{"Maps/ Into the Woods.kmp", k_src_Maps__Into_the_Woods_kmp, 124068, k_dig_Maps__Into_the_Woods_kmp},
    ContentFile{"Maps/ Invasion Bluffs.kmp", k_src_Maps__Invasion_Bluffs_kmp, 93918, k_dig_Maps__Invasion_Bluffs_kmp},
    ContentFile{"Maps/ Inwaari Temple.kmp", k_src_Maps__Inwaari_Temple_kmp, 143277, k_dig_Maps__Inwaari_Temple_kmp},
    ContentFile{"Maps/ Inzacata.kmp", k_src_Maps__Inzacata_kmp, 104035, k_dig_Maps__Inzacata_kmp},
    ContentFile{"Maps/ Iobar's Theatre.kmp", k_src_Maps__Iobar_s_Theatre_kmp, 113161, k_dig_Maps__Iobar_s_Theatre_kmp},
    ContentFile{"Maps/ Irontaste Lake.kmp", k_src_Maps__Irontaste_Lake_kmp, 126236, k_dig_Maps__Irontaste_Lake_kmp},
    ContentFile{"Maps/ Isle of Sand.kmp", k_src_Maps__Isle_of_Sand_kmp, 72018, k_dig_Maps__Isle_of_Sand_kmp},
    ContentFile{"Maps/ Ivy Mountains.kmp", k_src_Maps__Ivy_Mountains_kmp, 167701, k_dig_Maps__Ivy_Mountains_kmp},
    ContentFile{"Maps/ Jungle Adventure.kmp", k_src_Maps__Jungle_Adventure_kmp, 152076, k_dig_Maps__Jungle_Adventure_kmp},
    ContentFile{"Maps/ Jungle Hunt.kmp", k_src_Maps__Jungle_Hunt_kmp, 98992, k_dig_Maps__Jungle_Hunt_kmp},
    ContentFile{"Maps/ Jungle Island.kmp", k_src_Maps__Jungle_Island_kmp, 110196, k_dig_Maps__Jungle_Island_kmp},
    ContentFile{"Maps/ Kandran Moat.kmp", k_src_Maps__Kandran_Moat_kmp, 153552, k_dig_Maps__Kandran_Moat_kmp},
    ContentFile{"Maps/ Kingmaker Isle.kmp", k_src_Maps__Kingmaker_Isle_kmp, 122580, k_dig_Maps__Kingmaker_Isle_kmp},
    ContentFile{"Maps/ Kraken Temple.kmp", k_src_Maps__Kraken_Temple_kmp, 100439, k_dig_Maps__Kraken_Temple_kmp},
    ContentFile{"Maps/ Lantern District.kmp", k_src_Maps__Lantern_District_kmp, 116216, k_dig_Maps__Lantern_District_kmp},
    ContentFile{"Maps/ Lieber's Project.kmp", k_src_Maps__Lieber_s_Project_kmp, 118243, k_dig_Maps__Lieber_s_Project_kmp},
    ContentFile{"Maps/ Living Wastes.kmp", k_src_Maps__Living_Wastes_kmp, 97887, k_dig_Maps__Living_Wastes_kmp},
    ContentFile{"Maps/ Lobster Manor.kmp", k_src_Maps__Lobster_Manor_kmp, 116187, k_dig_Maps__Lobster_Manor_kmp},
    ContentFile{"Maps/ Long Canal.kmp", k_src_Maps__Long_Canal_kmp, 43425, k_dig_Maps__Long_Canal_kmp},
    ContentFile{"Maps/ Lost River Valley.kmp", k_src_Maps__Lost_River_Valley_kmp, 168539, k_dig_Maps__Lost_River_Valley_kmp},
    ContentFile{"Maps/ M'hari Outskirts.kmp", k_src_Maps__M_hari_Outskirts_kmp, 125663, k_dig_Maps__M_hari_Outskirts_kmp},
    ContentFile{"Maps/ Mana Quarry.kmp", k_src_Maps__Mana_Quarry_kmp, 53278, k_dig_Maps__Mana_Quarry_kmp},
    ContentFile{"Maps/ Manorhome.kmp", k_src_Maps__Manorhome_kmp, 163725, k_dig_Maps__Manorhome_kmp},
    ContentFile{"Maps/ Marina Largo.kmp", k_src_Maps__Marina_Largo_kmp, 62400, k_dig_Maps__Marina_Largo_kmp},
    ContentFile{"Maps/ Marlok Bay.kmp", k_src_Maps__Marlok_Bay_kmp, 106468, k_dig_Maps__Marlok_Bay_kmp},
    ContentFile{"Maps/ Mateo Grasslands.kmp", k_src_Maps__Mateo_Grasslands_kmp, 106820, k_dig_Maps__Mateo_Grasslands_kmp},
    ContentFile{"Maps/ Mithril Run.kmp", k_src_Maps__Mithril_Run_kmp, 68707, k_dig_Maps__Mithril_Run_kmp},
    ContentFile{"Maps/ Mogrium Mound.kmp", k_src_Maps__Mogrium_Mound_kmp, 129900, k_dig_Maps__Mogrium_Mound_kmp},
    ContentFile{"Maps/ Mountain Madness.kmp", k_src_Maps__Mountain_Madness_kmp, 159361, k_dig_Maps__Mountain_Madness_kmp},
    ContentFile{"Maps/ Mountain Temple.kmp", k_src_Maps__Mountain_Temple_kmp, 118231, k_dig_Maps__Mountain_Temple_kmp},
    ContentFile{"Maps/ Mud Fern Lakes.kmp", k_src_Maps__Mud_Fern_Lakes_kmp, 76373, k_dig_Maps__Mud_Fern_Lakes_kmp},
    ContentFile{"Maps/ Mukiltrom Valley.kmp", k_src_Maps__Mukiltrom_Valley_kmp, 85049, k_dig_Maps__Mukiltrom_Valley_kmp},
    ContentFile{"Maps/ Narmer Harbor.kmp", k_src_Maps__Narmer_Harbor_kmp, 152252, k_dig_Maps__Narmer_Harbor_kmp},
    ContentFile{"Maps/ Navigator Island.kmp", k_src_Maps__Navigator_Island_kmp, 88590, k_dig_Maps__Navigator_Island_kmp},
    ContentFile{"Maps/ Neegam's Pass.kmp", k_src_Maps__Neegam_s_Pass_kmp, 158978, k_dig_Maps__Neegam_s_Pass_kmp},
    ContentFile{"Maps/ New Hindigal.kmp", k_src_Maps__New_Hindigal_kmp, 106837, k_dig_Maps__New_Hindigal_kmp},
    ContentFile{"Maps/ Oggin Landing.kmp", k_src_Maps__Oggin_Landing_kmp, 112675, k_dig_Maps__Oggin_Landing_kmp},
    ContentFile{"Maps/ Oldhenge.kmp", k_src_Maps__Oldhenge_kmp, 165259, k_dig_Maps__Oldhenge_kmp},
    ContentFile{"Maps/ Oracle at Pentus.kmp", k_src_Maps__Oracle_at_Pentus_kmp, 122395, k_dig_Maps__Oracle_at_Pentus_kmp},
    ContentFile{"Maps/ Orc Rocks.kmp", k_src_Maps__Orc_Rocks_kmp, 69646, k_dig_Maps__Orc_Rocks_kmp},
    ContentFile{"Maps/ Overseer Island.kmp", k_src_Maps__Overseer_Island_kmp, 71178, k_dig_Maps__Overseer_Island_kmp},
    ContentFile{"Maps/ Overseer Plateau.kmp", k_src_Maps__Overseer_Plateau_kmp, 140162, k_dig_Maps__Overseer_Plateau_kmp},
    ContentFile{"Maps/ Parched Sea.kmp", k_src_Maps__Parched_Sea_kmp, 87999, k_dig_Maps__Parched_Sea_kmp},
    ContentFile{"Maps/ Path of Pardu.kmp", k_src_Maps__Path_of_Pardu_kmp, 94107, k_dig_Maps__Path_of_Pardu_kmp},
    ContentFile{"Maps/ Peasant Grove.kmp", k_src_Maps__Peasant_Grove_kmp, 110816, k_dig_Maps__Peasant_Grove_kmp},
    ContentFile{"Maps/ Peninsular Vina.kmp", k_src_Maps__Peninsular_Vina_kmp, 100101, k_dig_Maps__Peninsular_Vina_kmp},
    ContentFile{"Maps/ Peream Land.kmp", k_src_Maps__Peream_Land_kmp, 143931, k_dig_Maps__Peream_Land_kmp},
    ContentFile{"Maps/ Phantom Crest.kmp", k_src_Maps__Phantom_Crest_kmp, 129449, k_dig_Maps__Phantom_Crest_kmp},
    ContentFile{"Maps/ Plateau Aerinarr.kmp", k_src_Maps__Plateau_Aerinarr_kmp, 102472, k_dig_Maps__Plateau_Aerinarr_kmp},
    ContentFile{"Maps/ Precipices.kmp", k_src_Maps__Precipices_kmp, 137904, k_dig_Maps__Precipices_kmp},
    ContentFile{"Maps/ Qinzi Plazas.kmp", k_src_Maps__Qinzi_Plazas_kmp, 84638, k_dig_Maps__Qinzi_Plazas_kmp},
    ContentFile{"Maps/ Quartz Springs.kmp", k_src_Maps__Quartz_Springs_kmp, 82632, k_dig_Maps__Quartz_Springs_kmp},
    ContentFile{"Maps/ Red Rivers.kmp", k_src_Maps__Red_Rivers_kmp, 122110, k_dig_Maps__Red_Rivers_kmp},
    ContentFile{"Maps/ Riverfork Wood.kmp", k_src_Maps__Riverfork_Wood_kmp, 87684, k_dig_Maps__Riverfork_Wood_kmp},
    ContentFile{"Maps/ Riverlook.kmp", k_src_Maps__Riverlook_kmp, 91183, k_dig_Maps__Riverlook_kmp},
    ContentFile{"Maps/ Robber Road.kmp", k_src_Maps__Robber_Road_kmp, 98205, k_dig_Maps__Robber_Road_kmp},
    ContentFile{"Maps/ Rump's Roost.kmp", k_src_Maps__Rump_s_Roost_kmp, 118344, k_dig_Maps__Rump_s_Roost_kmp},
    ContentFile{"Maps/ Rynn's Valley.kmp", k_src_Maps__Rynn_s_Valley_kmp, 86571, k_dig_Maps__Rynn_s_Valley_kmp},
    ContentFile{"Maps/ Salt Pillars.kmp", k_src_Maps__Salt_Pillars_kmp, 87654, k_dig_Maps__Salt_Pillars_kmp},
    ContentFile{"Maps/ Sandy Shore.kmp", k_src_Maps__Sandy_Shore_kmp, 74977, k_dig_Maps__Sandy_Shore_kmp},
    ContentFile{"Maps/ Sardonic Isles.kmp", k_src_Maps__Sardonic_Isles_kmp, 71875, k_dig_Maps__Sardonic_Isles_kmp},
    ContentFile{"Maps/ Savage Isle.kmp", k_src_Maps__Savage_Isle_kmp, 118658, k_dig_Maps__Savage_Isle_kmp},
    ContentFile{"Maps/ Scribe's Slough.kmp", k_src_Maps__Scribe_s_Slough_kmp, 130764, k_dig_Maps__Scribe_s_Slough_kmp},
    ContentFile{"Maps/ Sea Castle.kmp", k_src_Maps__Sea_Castle_kmp, 75506, k_dig_Maps__Sea_Castle_kmp},
    ContentFile{"Maps/ Sea Snake.kmp", k_src_Maps__Sea_Snake_kmp, 91481, k_dig_Maps__Sea_Snake_kmp},
    ContentFile{"Maps/ Seas of Flame.kmp", k_src_Maps__Seas_of_Flame_kmp, 110792, k_dig_Maps__Seas_of_Flame_kmp},
    ContentFile{"Maps/ Seygon Canal.kmp", k_src_Maps__Seygon_Canal_kmp, 126102, k_dig_Maps__Seygon_Canal_kmp},
    ContentFile{"Maps/ Shiaugh Lakes.kmp", k_src_Maps__Shiaugh_Lakes_kmp, 175986, k_dig_Maps__Shiaugh_Lakes_kmp},
    ContentFile{"Maps/ Shifting Sands.kmp", k_src_Maps__Shifting_Sands_kmp, 74850, k_dig_Maps__Shifting_Sands_kmp},
    ContentFile{"Maps/ Signal Pointe.kmp", k_src_Maps__Signal_Pointe_kmp, 106651, k_dig_Maps__Signal_Pointe_kmp},
    ContentFile{"Maps/ Sinibad's Cove.kmp", k_src_Maps__Sinibad_s_Cove_kmp, 106365, k_dig_Maps__Sinibad_s_Cove_kmp},
    ContentFile{"Maps/ Siren Rocks.kmp", k_src_Maps__Siren_Rocks_kmp, 160964, k_dig_Maps__Siren_Rocks_kmp},
    ContentFile{"Maps/ Slaver Den.kmp", k_src_Maps__Slaver_Den_kmp, 137373, k_dig_Maps__Slaver_Den_kmp},
    ContentFile{"Maps/ Soulspit.kmp", k_src_Maps__Soulspit_kmp, 87792, k_dig_Maps__Soulspit_kmp},
    ContentFile{"Maps/ Sparkly Bay.kmp", k_src_Maps__Sparkly_Bay_kmp, 97626, k_dig_Maps__Sparkly_Bay_kmp},
    ContentFile{"Maps/ Spectre Keep.kmp", k_src_Maps__Spectre_Keep_kmp, 152514, k_dig_Maps__Spectre_Keep_kmp},
    ContentFile{"Maps/ Still Lake.kmp", k_src_Maps__Still_Lake_kmp, 75224, k_dig_Maps__Still_Lake_kmp},
    ContentFile{"Maps/ Stone Baths.kmp", k_src_Maps__Stone_Baths_kmp, 70356, k_dig_Maps__Stone_Baths_kmp},
    ContentFile{"Maps/ Streets of Pain.kmp", k_src_Maps__Streets_of_Pain_kmp, 19760, k_dig_Maps__Streets_of_Pain_kmp},
    ContentFile{"Maps/ Syphon Channels.kmp", k_src_Maps__Syphon_Channels_kmp, 132268, k_dig_Maps__Syphon_Channels_kmp},
    ContentFile{"Maps/ Talgath's Toll.kmp", k_src_Maps__Talgath_s_Toll_kmp, 121141, k_dig_Maps__Talgath_s_Toll_kmp},
    ContentFile{"Maps/ Tartaglia Narrows.kmp", k_src_Maps__Tartaglia_Narrows_kmp, 98545, k_dig_Maps__Tartaglia_Narrows_kmp},
    ContentFile{"Maps/ Tarza's River.kmp", k_src_Maps__Tarza_s_River_kmp, 99724, k_dig_Maps__Tarza_s_River_kmp},
    ContentFile{"Maps/ Temple of Blood.kmp", k_src_Maps__Temple_of_Blood_kmp, 66364, k_dig_Maps__Temple_of_Blood_kmp},
    ContentFile{"Maps/ Tenfinger Road.kmp", k_src_Maps__Tenfinger_Road_kmp, 105152, k_dig_Maps__Tenfinger_Road_kmp},
    ContentFile{"Maps/ Terror Hamlet.kmp", k_src_Maps__Terror_Hamlet_kmp, 69095, k_dig_Maps__Terror_Hamlet_kmp},
    ContentFile{"Maps/ Terror Town.kmp", k_src_Maps__Terror_Town_kmp, 118426, k_dig_Maps__Terror_Town_kmp},
    ContentFile{"Maps/ The Glavnos.kmp", k_src_Maps__The_Glavnos_kmp, 145277, k_dig_Maps__The_Glavnos_kmp},
    ContentFile{"Maps/ The Lochs.kmp", k_src_Maps__The_Lochs_kmp, 138502, k_dig_Maps__The_Lochs_kmp},
    ContentFile{"Maps/ The Magic Knot.kmp", k_src_Maps__The_Magic_Knot_kmp, 100628, k_dig_Maps__The_Magic_Knot_kmp},
    ContentFile{"Maps/ The Muldoons.kmp", k_src_Maps__The_Muldoons_kmp, 74930, k_dig_Maps__The_Muldoons_kmp},
    ContentFile{"Maps/ The Quandary.kmp", k_src_Maps__The_Quandary_kmp, 81025, k_dig_Maps__The_Quandary_kmp},
    ContentFile{"Maps/ The Sea Wood.kmp", k_src_Maps__The_Sea_Wood_kmp, 98768, k_dig_Maps__The_Sea_Wood_kmp},
    ContentFile{"Maps/ The Vault.kmp", k_src_Maps__The_Vault_kmp, 74389, k_dig_Maps__The_Vault_kmp},
    ContentFile{"Maps/ Theatre of Cruelty.kmp", k_src_Maps__Theatre_of_Cruelty_kmp, 113101, k_dig_Maps__Theatre_of_Cruelty_kmp},
    ContentFile{"Maps/ Thorn Boscage.kmp", k_src_Maps__Thorn_Boscage_kmp, 79778, k_dig_Maps__Thorn_Boscage_kmp},
    ContentFile{"Maps/ Three Jewels.kmp", k_src_Maps__Three_Jewels_kmp, 65013, k_dig_Maps__Three_Jewels_kmp},
    ContentFile{"Maps/ Toad River.kmp", k_src_Maps__Toad_River_kmp, 105197, k_dig_Maps__Toad_River_kmp},
    ContentFile{"Maps/ Treehenge.kmp", k_src_Maps__Treehenge_kmp, 51060, k_dig_Maps__Treehenge_kmp},
    ContentFile{"Maps/ Tribal Shores.kmp", k_src_Maps__Tribal_Shores_kmp, 81754, k_dig_Maps__Tribal_Shores_kmp},
    ContentFile{"Maps/ Tribelands.kmp", k_src_Maps__Tribelands_kmp, 86348, k_dig_Maps__Tribelands_kmp},
    ContentFile{"Maps/ Troubled Waters.kmp", k_src_Maps__Troubled_Waters_kmp, 144131, k_dig_Maps__Troubled_Waters_kmp},
    ContentFile{"Maps/ Twisted Grove.kmp", k_src_Maps__Twisted_Grove_kmp, 51242, k_dig_Maps__Twisted_Grove_kmp},
    ContentFile{"Maps/ Twitching Rock.kmp", k_src_Maps__Twitching_Rock_kmp, 113972, k_dig_Maps__Twitching_Rock_kmp},
    ContentFile{"Maps/ Two Sins.kmp", k_src_Maps__Two_Sins_kmp, 113266, k_dig_Maps__Two_Sins_kmp},
    ContentFile{"Maps/ Ulasem.kmp", k_src_Maps__Ulasem_kmp, 55321, k_dig_Maps__Ulasem_kmp},
    ContentFile{"Maps/ Unholy Purpose.kmp", k_src_Maps__Unholy_Purpose_kmp, 138860, k_dig_Maps__Unholy_Purpose_kmp},
    ContentFile{"Maps/ Urban Riverside.kmp", k_src_Maps__Urban_Riverside_kmp, 127905, k_dig_Maps__Urban_Riverside_kmp},
    ContentFile{"Maps/ Valysia City.kmp", k_src_Maps__Valysia_City_kmp, 172172, k_dig_Maps__Valysia_City_kmp},
    ContentFile{"Maps/ Verdun Cliffs.kmp", k_src_Maps__Verdun_Cliffs_kmp, 111846, k_dig_Maps__Verdun_Cliffs_kmp},
    ContentFile{"Maps/ Volcanic Isles.kmp", k_src_Maps__Volcanic_Isles_kmp, 102464, k_dig_Maps__Volcanic_Isles_kmp},
    ContentFile{"Maps/ Volcanic Stone.kmp", k_src_Maps__Volcanic_Stone_kmp, 114773, k_dig_Maps__Volcanic_Stone_kmp},
    ContentFile{"Maps/ Voyager Isles.kmp", k_src_Maps__Voyager_Isles_kmp, 131302, k_dig_Maps__Voyager_Isles_kmp},
    ContentFile{"Maps/ Walls of Carin Vel.kmp", k_src_Maps__Walls_of_Carin_Vel_kmp, 158424, k_dig_Maps__Walls_of_Carin_Vel_kmp},
    ContentFile{"Maps/ Walls of Elam.kmp", k_src_Maps__Walls_of_Elam_kmp, 125916, k_dig_Maps__Walls_of_Elam_kmp},
    ContentFile{"Maps/ Waterworks.kmp", k_src_Maps__Waterworks_kmp, 41695, k_dig_Maps__Waterworks_kmp},
    ContentFile{"Maps/ Whispering Wood.kmp", k_src_Maps__Whispering_Wood_kmp, 92361, k_dig_Maps__Whispering_Wood_kmp},
    ContentFile{"Maps/ Windswept Isle.kmp", k_src_Maps__Windswept_Isle_kmp, 85785, k_dig_Maps__Windswept_Isle_kmp},
    ContentFile{"Maps/ Worm Wood.kmp", k_src_Maps__Worm_Wood_kmp, 38208, k_dig_Maps__Worm_Wood_kmp},
    ContentFile{"Maps/ Yew Wood.kmp", k_src_Maps__Yew_Wood_kmp, 133993, k_dig_Maps__Yew_Wood_kmp},
    ContentFile{"Maps/ Zhon Highlands.kmp", k_src_Maps__Zhon_Highlands_kmp, 74085, k_dig_Maps__Zhon_Highlands_kmp},
    ContentFile{"Maps/ Zhorl Valley.kmp", k_src_Maps__Zhorl_Valley_kmp, 106815, k_dig_Maps__Zhorl_Valley_kmp},
    ContentFile{"Maps/ Zirra Channel.kmp", k_src_Maps__Zirra_Channel_kmp, 107841, k_dig_Maps__Zirra_Channel_kmp},
    ContentFile{"Music/track1.wav", k_src_Music_track1_wav, 5203004, k_dig_Music_track1_wav},
    ContentFile{"Music/track10.wav", k_src_Music_track10_wav, 4156520, k_dig_Music_track10_wav},
    ContentFile{"Music/track11.wav", k_src_Music_track11_wav, 3529788, k_dig_Music_track11_wav},
    ContentFile{"Music/track12.wav", k_src_Music_track12_wav, 3690556, k_dig_Music_track12_wav},
    ContentFile{"Music/track13.wav", k_src_Music_track13_wav, 3653692, k_dig_Music_track13_wav},
    ContentFile{"Music/track14.wav", k_src_Music_track14_wav, 3895400, k_dig_Music_track14_wav},
    ContentFile{"Music/track15.wav", k_src_Music_track15_wav, 4216892, k_dig_Music_track15_wav},
    ContentFile{"Music/track16.wav", k_src_Music_track16_wav, 5030972, k_dig_Music_track16_wav},
    ContentFile{"Music/track17.wav", k_src_Music_track17_wav, 3958844, k_dig_Music_track17_wav},
    ContentFile{"Music/track18.wav", k_src_Music_track18_wav, 4180028, k_dig_Music_track18_wav},
    ContentFile{"Music/track19.wav", k_src_Music_track19_wav, 5231676, k_dig_Music_track19_wav},
    ContentFile{"Music/track2.wav", k_src_Music_track2_wav, 5371964, k_dig_Music_track2_wav},
    ContentFile{"Music/track20.wav", k_src_Music_track20_wav, 3627068, k_dig_Music_track20_wav},
    ContentFile{"Music/track3.wav", k_src_Music_track3_wav, 4019260, k_dig_Music_track3_wav},
    ContentFile{"Music/track4.wav", k_src_Music_track4_wav, 4408380, k_dig_Music_track4_wav},
    ContentFile{"Music/track5.wav", k_src_Music_track5_wav, 3757116, k_dig_Music_track5_wav},
    ContentFile{"Music/track6.wav", k_src_Music_track6_wav, 4305980, k_dig_Music_track6_wav},
    ContentFile{"Music/track7.wav", k_src_Music_track7_wav, 3859560, k_dig_Music_track7_wav},
    ContentFile{"Music/track8.wav", k_src_Music_track8_wav, 4687976, k_dig_Music_track8_wav},
    ContentFile{"Music/track9.wav", k_src_Music_track9_wav, 3917928, k_dig_Music_track9_wav},
    ContentFile{"Movies/Aramon.bik", k_src_Movies_Aramon_bik, 1013072, k_dig_Movies_Aramon_bik},
    ContentFile{"Movies/CREDITS.BIK", k_src_Movies_CREDITS_BIK, 7581908, k_dig_Movies_CREDITS_BIK},
    ContentFile{"Movies/Creon.bik", k_src_Movies_Creon_bik, 1558776, k_dig_Movies_Creon_bik},
    ContentFile{"Movies/Gui/GIRL4.BIK", k_src_Movies_Gui_GIRL4_BIK, 27104, k_dig_Movies_Gui_GIRL4_BIK},
    ContentFile{"Movies/Gui/GIRL5.BIK", k_src_Movies_Gui_GIRL5_BIK, 130512, k_dig_Movies_Gui_GIRL5_BIK},
    ContentFile{"Movies/Gui/GIRL6.BIK", k_src_Movies_Gui_GIRL6_BIK, 73664, k_dig_Movies_Gui_GIRL6_BIK},
    ContentFile{"Movies/Gui/GIRL7.BIK", k_src_Movies_Gui_GIRL7_BIK, 105332, k_dig_Movies_Gui_GIRL7_BIK},
    ContentFile{"Movies/Gui/KNIGHT4.BIK", k_src_Movies_Gui_KNIGHT4_BIK, 25960, k_dig_Movies_Gui_KNIGHT4_BIK},
    ContentFile{"Movies/Gui/KNIGHT5.BIK", k_src_Movies_Gui_KNIGHT5_BIK, 363816, k_dig_Movies_Gui_KNIGHT5_BIK},
    ContentFile{"Movies/Gui/KNIGHT6.BIK", k_src_Movies_Gui_KNIGHT6_BIK, 25960, k_dig_Movies_Gui_KNIGHT6_BIK},
    ContentFile{"Movies/Gui/KNIGHT7.BIK", k_src_Movies_Gui_KNIGHT7_BIK, 188124, k_dig_Movies_Gui_KNIGHT7_BIK},
    ContentFile{"Movies/Gui/Loadscreen.bik", k_src_Movies_Gui_Loadscreen_bik, 3718632, k_dig_Movies_Gui_Loadscreen_bik},
    ContentFile{"Movies/Gui/SNORT4.BIK", k_src_Movies_Gui_SNORT4_BIK, 9344, k_dig_Movies_Gui_SNORT4_BIK},
    ContentFile{"Movies/Gui/SNORT5.BIK", k_src_Movies_Gui_SNORT5_BIK, 66720, k_dig_Movies_Gui_SNORT5_BIK},
    ContentFile{"Movies/Gui/SNORT6.BIK", k_src_Movies_Gui_SNORT6_BIK, 9344, k_dig_Movies_Gui_SNORT6_BIK},
    ContentFile{"Movies/Gui/SNORT7.BIK", k_src_Movies_Gui_SNORT7_BIK, 9344, k_dig_Movies_Gui_SNORT7_BIK},
    ContentFile{"Movies/Gui/machine4.bik", k_src_Movies_Gui_machine4_bik, 27060, k_dig_Movies_Gui_machine4_bik},
    ContentFile{"Movies/Gui/machine5.bik", k_src_Movies_Gui_machine5_bik, 342312, k_dig_Movies_Gui_machine5_bik},
    ContentFile{"Movies/Gui/machine6.bik", k_src_Movies_Gui_machine6_bik, 333756, k_dig_Movies_Gui_machine6_bik},
    ContentFile{"Movies/Gui/machine7.bik", k_src_Movies_Gui_machine7_bik, 538544, k_dig_Movies_Gui_machine7_bik},
    ContentFile{"Movies/INTRO.BIK", k_src_Movies_INTRO_BIK, 16465552, k_dig_Movies_INTRO_BIK},
    ContentFile{"Movies/LOGO.BIK", k_src_Movies_LOGO_BIK, 2144748, k_dig_Movies_LOGO_BIK},
    ContentFile{"Movies/PostTakCredits.bik", k_src_Movies_PostTakCredits_bik, 7078392, k_dig_Movies_PostTakCredits_bik},
    ContentFile{"Movies/TakMission01_mt.bik", k_src_Movies_TakMission01_mt_bik, 7684740, k_dig_Movies_TakMission01_mt_bik},
    ContentFile{"Movies/TakMission19_ph.bik", k_src_Movies_TakMission19_ph_bik, 9450564, k_dig_Movies_TakMission19_ph_bik},
    ContentFile{"Movies/TakMission34_mt.bik", k_src_Movies_TakMission34_mt_bik, 3691104, k_dig_Movies_TakMission34_mt_bik},
    ContentFile{"Movies/Takx01_dh.bik", k_src_Movies_Takx01_dh_bik, 7998520, k_dig_Movies_Takx01_dh_bik},
    ContentFile{"Movies/Takx02_ph.bik", k_src_Movies_Takx02_ph_bik, 6893904, k_dig_Movies_Takx02_ph_bik},
    ContentFile{"Movies/Takx03_ph.bik", k_src_Movies_Takx03_ph_bik, 8594384, k_dig_Movies_Takx03_ph_bik},
    ContentFile{"Movies/Takx04_ph.bik", k_src_Movies_Takx04_ph_bik, 9815564, k_dig_Movies_Takx04_ph_bik},
    ContentFile{"Movies/Takx05_ph.bik", k_src_Movies_Takx05_ph_bik, 9276628, k_dig_Movies_Takx05_ph_bik},
    ContentFile{"Movies/Takx06_dh.bik", k_src_Movies_Takx06_dh_bik, 8416676, k_dig_Movies_Takx06_dh_bik},
    ContentFile{"Movies/Takx07_ph.bik", k_src_Movies_Takx07_ph_bik, 10930740, k_dig_Movies_Takx07_ph_bik},
    ContentFile{"Movies/Takx08_ph.bik", k_src_Movies_Takx08_ph_bik, 8101396, k_dig_Movies_Takx08_ph_bik},
    ContentFile{"Movies/Takx09_mt.bik", k_src_Movies_Takx09_mt_bik, 6918164, k_dig_Movies_Takx09_mt_bik},
    ContentFile{"Movies/Takx10_mt.bik", k_src_Movies_Takx10_mt_bik, 8076004, k_dig_Movies_Takx10_mt_bik},
    ContentFile{"Movies/Takx11_mt.bik", k_src_Movies_Takx11_mt_bik, 5883976, k_dig_Movies_Takx11_mt_bik},
    ContentFile{"Movies/Takx12_mt.bik", k_src_Movies_Takx12_mt_bik, 5235496, k_dig_Movies_Takx12_mt_bik},
    ContentFile{"Movies/Takx13_mt.bik", k_src_Movies_Takx13_mt_bik, 9772268, k_dig_Movies_Takx13_mt_bik},
    ContentFile{"Movies/Takx14_mt.bik", k_src_Movies_Takx14_mt_bik, 7231144, k_dig_Movies_Takx14_mt_bik},
    ContentFile{"Movies/Takx15_dh.bik", k_src_Movies_Takx15_dh_bik, 6791504, k_dig_Movies_Takx15_dh_bik},
    ContentFile{"Movies/Takx16_mt.bik", k_src_Movies_Takx16_mt_bik, 7956608, k_dig_Movies_Takx16_mt_bik},
    ContentFile{"Movies/Takx17_ph.bik", k_src_Movies_Takx17_ph_bik, 7875920, k_dig_Movies_Takx17_ph_bik},
    ContentFile{"Movies/Takx18_ph.bik", k_src_Movies_Takx18_ph_bik, 8201448, k_dig_Movies_Takx18_ph_bik},
    ContentFile{"Movies/Takx19_dh.bik", k_src_Movies_Takx19_dh_bik, 9260968, k_dig_Movies_Takx19_dh_bik},
    ContentFile{"Movies/Takx20_dh.bik", k_src_Movies_Takx20_dh_bik, 10643416, k_dig_Movies_Takx20_dh_bik},
    ContentFile{"Movies/Takx21_dh.bik", k_src_Movies_Takx21_dh_bik, 7685656, k_dig_Movies_Takx21_dh_bik},
    ContentFile{"Movies/Takx22_mt.bik", k_src_Movies_Takx22_mt_bik, 8047824, k_dig_Movies_Takx22_mt_bik},
    ContentFile{"Movies/Takx23_ph.bik", k_src_Movies_Takx23_ph_bik, 6643572, k_dig_Movies_Takx23_ph_bik},
    ContentFile{"Movies/Takx24_mt.bik", k_src_Movies_Takx24_mt_bik, 11170100, k_dig_Movies_Takx24_mt_bik},
    ContentFile{"Movies/Takx25_dh.bik", k_src_Movies_Takx25_dh_bik, 7864668, k_dig_Movies_Takx25_dh_bik},
    ContentFile{"Movies/Taros.bik", k_src_Movies_Taros_bik, 1011592, k_dig_Movies_Taros_bik},
    ContentFile{"Movies/VICTORY.BIK", k_src_Movies_VICTORY_BIK, 22029752, k_dig_Movies_VICTORY_BIK},
    ContentFile{"Movies/Veruna.bik", k_src_Movies_Veruna_bik, 1008080, k_dig_Movies_Veruna_bik},
    ContentFile{"Movies/Zhon.bik", k_src_Movies_Zhon_bik, 977548, k_dig_Movies_Zhon_bik},
    ContentFile{"Movies/posttakmission24_mt.bik", k_src_Movies_posttakmission24_mt_bik, 7771536, k_dig_Movies_posttakmission24_mt_bik},
    ContentFile{"Movies/takmission02_mt.bik", k_src_Movies_takmission02_mt_bik, 5728960, k_dig_Movies_takmission02_mt_bik},
    ContentFile{"Movies/takmission03_mt.bik", k_src_Movies_takmission03_mt_bik, 8942004, k_dig_Movies_takmission03_mt_bik},
    ContentFile{"Movies/takmission04_ph.bik", k_src_Movies_takmission04_ph_bik, 4481592, k_dig_Movies_takmission04_ph_bik},
    ContentFile{"Movies/takmission05_dh.bik", k_src_Movies_takmission05_dh_bik, 5894224, k_dig_Movies_takmission05_dh_bik},
    ContentFile{"Movies/takmission06_ph.bik", k_src_Movies_takmission06_ph_bik, 7511956, k_dig_Movies_takmission06_ph_bik},
    ContentFile{"Movies/takmission07_ph.bik", k_src_Movies_takmission07_ph_bik, 4958644, k_dig_Movies_takmission07_ph_bik},
    ContentFile{"Movies/takmission08_dh.bik", k_src_Movies_takmission08_dh_bik, 5975364, k_dig_Movies_takmission08_dh_bik},
    ContentFile{"Movies/takmission09_dh.bik", k_src_Movies_takmission09_dh_bik, 5517588, k_dig_Movies_takmission09_dh_bik},
    ContentFile{"Movies/takmission10_dh.bik", k_src_Movies_takmission10_dh_bik, 1807272, k_dig_Movies_takmission10_dh_bik},
    ContentFile{"Movies/takmission11_dh.bik", k_src_Movies_takmission11_dh_bik, 4051372, k_dig_Movies_takmission11_dh_bik},
    ContentFile{"Movies/takmission12_mt.bik", k_src_Movies_takmission12_mt_bik, 6984740, k_dig_Movies_takmission12_mt_bik},
    ContentFile{"Movies/takmission13_ph.bik", k_src_Movies_takmission13_ph_bik, 5906920, k_dig_Movies_takmission13_ph_bik},
    ContentFile{"Movies/takmission14_ph.bik", k_src_Movies_takmission14_ph_bik, 4729564, k_dig_Movies_takmission14_ph_bik},
    ContentFile{"Movies/takmission15_ph.bik", k_src_Movies_takmission15_ph_bik, 5549892, k_dig_Movies_takmission15_ph_bik},
    ContentFile{"Movies/takmission16_mt.bik", k_src_Movies_takmission16_mt_bik, 7429376, k_dig_Movies_takmission16_mt_bik},
    ContentFile{"Movies/takmission17_mt.bik", k_src_Movies_takmission17_mt_bik, 6542388, k_dig_Movies_takmission17_mt_bik},
    ContentFile{"Movies/takmission18_ph.bik", k_src_Movies_takmission18_ph_bik, 3368668, k_dig_Movies_takmission18_ph_bik},
    ContentFile{"Movies/takmission20_ph.bik", k_src_Movies_takmission20_ph_bik, 5433700, k_dig_Movies_takmission20_ph_bik},
    ContentFile{"Movies/takmission21_ph.bik", k_src_Movies_takmission21_ph_bik, 4691084, k_dig_Movies_takmission21_ph_bik},
    ContentFile{"Movies/takmission22_ph.bik", k_src_Movies_takmission22_ph_bik, 2959672, k_dig_Movies_takmission22_ph_bik},
    ContentFile{"Movies/takmission23_ph.bik", k_src_Movies_takmission23_ph_bik, 5638004, k_dig_Movies_takmission23_ph_bik},
    ContentFile{"Movies/takmission24_mt.bik", k_src_Movies_takmission24_mt_bik, 3948604, k_dig_Movies_takmission24_mt_bik},
    ContentFile{"Movies/takmission25_dh.bik", k_src_Movies_takmission25_dh_bik, 8111116, k_dig_Movies_takmission25_dh_bik},
    ContentFile{"Movies/takmission26_dh.bik", k_src_Movies_takmission26_dh_bik, 6294540, k_dig_Movies_takmission26_dh_bik},
    ContentFile{"Movies/takmission27_mt.bik", k_src_Movies_takmission27_mt_bik, 5647616, k_dig_Movies_takmission27_mt_bik},
    ContentFile{"Movies/takmission28_dh.bik", k_src_Movies_takmission28_dh_bik, 8005948, k_dig_Movies_takmission28_dh_bik},
    ContentFile{"Movies/takmission29_dh.bik", k_src_Movies_takmission29_dh_bik, 5713208, k_dig_Movies_takmission29_dh_bik},
    ContentFile{"Movies/takmission30_dh.bik", k_src_Movies_takmission30_dh_bik, 5045736, k_dig_Movies_takmission30_dh_bik},
    ContentFile{"Movies/takmission31_dh.bik", k_src_Movies_takmission31_dh_bik, 5563200, k_dig_Movies_takmission31_dh_bik},
    ContentFile{"Movies/takmission32_mt.bik", k_src_Movies_takmission32_mt_bik, 6081080, k_dig_Movies_takmission32_mt_bik},
    ContentFile{"Movies/takmission33_mt.bik", k_src_Movies_takmission33_mt_bik, 4011180, k_dig_Movies_takmission33_mt_bik},
    ContentFile{"Movies/takmission35_mt.bik", k_src_Movies_takmission35_mt_bik, 6452248, k_dig_Movies_takmission35_mt_bik},
    ContentFile{"Movies/takmission36_mt.bik", k_src_Movies_takmission36_mt_bik, 8817128, k_dig_Movies_takmission36_mt_bik},
    ContentFile{"Movies/takmission37_mt.bik", k_src_Movies_takmission37_mt_bik, 5332612, k_dig_Movies_takmission37_mt_bik},
    ContentFile{"Movies/takmission38_mt.bik", k_src_Movies_takmission38_mt_bik, 9574320, k_dig_Movies_takmission38_mt_bik},
    ContentFile{"Movies/takmission39_mt.bik", k_src_Movies_takmission39_mt_bik, 5275576, k_dig_Movies_takmission39_mt_bik},
    ContentFile{"Movies/takmission39a_mt.bik", k_src_Movies_takmission39a_mt_bik, 4609168, k_dig_Movies_takmission39a_mt_bik},
    ContentFile{"Movies/takmission40_dh.bik", k_src_Movies_takmission40_dh_bik, 7999476, k_dig_Movies_takmission40_dh_bik},
    ContentFile{"Movies/takmission41_dh.bik", k_src_Movies_takmission41_dh_bik, 3089492, k_dig_Movies_takmission41_dh_bik},
    ContentFile{"Movies/takmission42_dh.bik", k_src_Movies_takmission42_dh_bik, 9779440, k_dig_Movies_takmission42_dh_bik},
    ContentFile{"Movies/takmission43_ph.bik", k_src_Movies_takmission43_ph_bik, 2846168, k_dig_Movies_takmission43_ph_bik},
    ContentFile{"Movies/takmission44_dh.bik", k_src_Movies_takmission44_dh_bik, 7370624, k_dig_Movies_takmission44_dh_bik},
    ContentFile{"Movies/takmission45_ph.bik", k_src_Movies_takmission45_ph_bik, 2849568, k_dig_Movies_takmission45_ph_bik},
    ContentFile{"Movies/takmission46_dh.bik", k_src_Movies_takmission46_dh_bik, 8030848, k_dig_Movies_takmission46_dh_bik},
    ContentFile{"Movies/takmission47_ph.bik", k_src_Movies_takmission47_ph_bik, 8815364, k_dig_Movies_takmission47_ph_bik},
};
constexpr std::string_view k_src_IPData_hpi[]{"IPData.hpi"};
constexpr oa::base::sha256::Digest k_dig_IPData_hpi[]{oa::base::sha256::parse_hex(
    "4c7fbe0a71c6ed8c4169681a5690e23f6129fe02ca663fa978acb3aa901a48d4").value()};
constexpr std::string_view k_src_IPEnglish_hpi[]{"IPEnglish.hpi"};
constexpr oa::base::sha256::Digest k_dig_IPEnglish_hpi[]{oa::base::sha256::parse_hex(
    "5c7242d783cace7f1ad6ad45fdc3323f9f0a9d2aa45903fb2df23de43331f168").value()};
constexpr std::string_view k_src_IPMissions_hpi[]{"IPMissions.hpi"};
constexpr oa::base::sha256::Digest k_dig_IPMissions_hpi[]{oa::base::sha256::parse_hex(
    "094f3c143ea4a7dddef4ee3f7606c2670075874a24b74fdd993c3f8954d2615f").value()};
constexpr std::string_view k_src_IPSections_hpi[]{"IPSections.hpi"};
constexpr oa::base::sha256::Digest k_dig_IPSections_hpi[]{oa::base::sha256::parse_hex(
    "82c5556c06cb26a74bad41e432f771ad05bbef423f47c7356d44c7b60e8b7e47").value()};
constexpr ContentFile k_files_iron_plague[]{
    ContentFile{"IPData.hpi", k_src_IPData_hpi, 51012805, k_dig_IPData_hpi},
    ContentFile{"IPEnglish.hpi", k_src_IPEnglish_hpi, 10543045, k_dig_IPEnglish_hpi},
    ContentFile{"IPMissions.hpi", k_src_IPMissions_hpi, 2495231, k_dig_IPMissions_hpi},
    ContentFile{"IPSections.hpi", k_src_IPSections_hpi, 6762958, k_dig_IPSections_hpi},
};
constexpr std::string_view k_src_demo_hpi[]{"demo.hpi"};
constexpr oa::base::sha256::Digest k_dig_demo_hpi[]{oa::base::sha256::parse_hex(
    "8359b445eaa32bc4565a5885be7f458bbee7c3b6ead3a425d72b91d9d2bf2766").value()};
constexpr ContentFile k_files_kingdoms_demo[]{
    ContentFile{"demo.hpi", k_src_demo_hpi, 30058928, k_dig_demo_hpi},
};
