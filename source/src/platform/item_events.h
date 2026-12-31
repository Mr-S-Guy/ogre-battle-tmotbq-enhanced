// US campaign events. Stage IDs are zero-based. Distinct choices that yield
// the same reward at the same site are grouped together. See the labels in
// the local event listing for flags and conditions. Random rolls are separate.
#pragma once
static const struct {int id,stage;const char *place,*hint;} item_events[]={
    {1,16,"Boss victory",
     "Defeat Gares with Norn in your army and room for Debonair. Decline his offer to join."}, // SA309
    {2,10,"Boss victory",
     "Defeat Figaro with Debonair in your army."}, // S9874
    {3,21,"Boss victory",
     "Defeat Luvalon."}, // SAB82
    {4,27,"Shiggult",
     "Return after victory if Fogel did not join your army."}, // SB558
    {5,20,"Hidden temple N of Habolone",
     "Visit the hidden temple before victory."}, // SAB65
    {6,25,"Muspelm",
     "Return after victory if Slust did not join your army."}, // SB264
    {7,8,"Hidden temple in the northwest",
     "Visit with at least 35 reputation. You can return after victory."}, // S9603
    {14,14,"Ruskayah",
     "Visit before victory."}, // SA0E8
    {23,20,"Temple W of Ochiwalong",
     "Visit the temple before victory."}, // SAB50
    {24,19,"Harmhella",
     "Return after victory with at least 65 reputation."}, // SA97B
    {32,29,"Hidden Masswan",
     "Visit the hidden town southeast of Bright Rock."}, // SB934
    {37,21,"Hidden Tridan SW of San Martin",
     "Before victory, agree to learn Luvalon's weakness. Accept the 150,000 Goth fee on your first visit."}, // SAC2F
    {40,4,"Hidden temple SE of Elsrum",
     "Visit the hidden temple before victory."}, // S904D
    {47,3,"Hidden Alagoyas NE of Vyer",
     "Visit before victory."}, // S8F2F
    {77,14,"Valhalla",
     "Return after victory with at least 36 reputation."}, // SA00B
    {101,26,"Hidden temple E of Kauffa",
     "After victory, bring the Tablet of Yaru."}, // SB516
    {102,17,"Killig Abal",
     "Return after victory with at least 80 reputation."}, // SA50C
    {103,3,"Hidden Para N of Vyer",
     "After victory, show the Gem of Doun. You keep the gem."}, // S8EF9
    {104,6,"Hidden Kal Robst NW of Zenobia",
     "Return after victory with Tristan in your army."}, // S9308
    {105,17,"Killig Abal",
     "Return after victory with less than 20 reputation."}, // SA54C
    {106,1,"Hidden Fallsala SW of Valikesh",
     "After victory, talk to the people of Valikesh, then visit Fallsala."}, // S8C3A
    {107,17,"Tekshigahve",
     "Return after victory with at least 65 reputation."}, // SA5B6
    {108,12,"Sahnfan",
     "Return after victory with at least 40 reputation."}, // S9BBE
    {109,17,"Plinsport",
     "Before victory, accept the pirate's job in Matagalp. Visit Plinsport, then return with the Amatsu Statue."}, // SA606
    {110,17,"Matagalp",
     "First visit before victory with less than 56 reputation. Accept the pirate's job, then return with Mulmy's Map."}, // SA626
    {111,3,"Hidden Para N of Vyer",
     "Before victory, deliver the Evil Censer from Vyer."}, // S8EED
    {111,9,"Somyul",
     "Before victory, visit with at least 45 reputation and 55 Lord ALI. Return with the Golden Beehive."}, // S9747
    {111,11,"Felgahnna",
     "Return after victory with 25 to 50 reputation and accept a share of the loot."}, // S9A08
    {111,17,"Killig Abal",
     "Return after victory with 60 to 79 reputation."}, // SA51C
    {111,23,"Hidden El' Kedah W of Dalna",
     "Return after victory."}, // SAF95
    {111,27,"Mupan",
     "Return after victory."}, // SB682
    {112,17,"Killig Abal",
     "Return after victory with 40 to 59 reputation."}, // SA52C
    {113,17,"Killig Abal",
     "Return after victory with 20 to 39 reputation."}, // SA53C
    {114,2,"Hidden temple W of Parcival",
     "Before victory, visit Latingurue, speak to Canopus in Bah'Wahl, then revisit Latingurue. Agree to help Yulia."}, // S8E07
    {115,10,"Bosetyn",
     "Visit before victory with at least 70 reputation."}, // S989F
    {116,3,"Hidden Para N of Vyer",
     "After victory, with at least 70 reputation and no Gem of Doun, accept the request."}, // S8F0C
    {117,10,"Bosetyn",
     "Visit before victory with 30 to 69 reputation."}, // S98B2
    {118,17,"Laseive",
     "Before victory, follow the pirate quest to Esquintora. Buy the fur in Laseive for all your money and 3 rep."}, // SA4A2
    {118,17,"Laseive",
     "Before victory, refuse the purchase in Laseive. Return with the Golden Goblet to trade for the fur."}, // SA4CE
    {119,2,"Chang'Gal",
     "Before victory, visit before hearing about Yulia on your return to Latingurue."}, // S8D7B
    {120,10,"Bosetyn",
     "Visit before victory with less than 30 reputation."}, // S98C3
    {121,13,"Hidden Sanbelnar E of Bolon Ya",
     "Deliver the Evil Censer in Pogrom Forest first. Before victory here, accept the statue. Costs 5 reputation."}, // S9EFA
    {121,17,"Hidden Heskalansa NE of Komaya",
     "Before victory, leave the monk's temple during the pirate quest. Without the song, pay 100,000 Goth here."}, // SA68F
    {121,17,"Temple W of Tekshigahve",
     "Before victory, follow the pirate quest through Stun Creek. Fight the monk at the temple. Costs 30 reputation."}, // SA735
    {122,10,"Kalbia",
     "Return after victory with 25 to 55 reputation."}, // S9885
    {122,17,"Stun Creek",
     "During the pirate quest, refuse to buy Zebra Fur in Laseive. Visit Stun Creek, then return with the Song of Sodoh."}, // SA465
    {124,17,"Esquintora",
     "Before victory, take the job in Matagalp. Visit Plinsport, then Esquintora. Return with Zebra Fur."}, // SA576
    {127,3,"Vyer",
     "Before victory, with reputation below 60, accept the delivery to Toad."}, // S8E4E
    {128,17,"Esquintora",
     "Trade Zebra Fur for the Amatsu Statue before victory. Return after victory."}, // SA593
    {129,17,"Hidden Pirallel NW of Laseive",
     "Visit before victory."}, // SA67B
    {130,18,"Kahrngarn",
     "Return after victory with less than 46 reputation."}, // SA7BF
    {131,19,"Harmhella",
     "Return after victory with less than 46 reputation."}, // SA96B
    {132,21,"Hidden Lon Loques W of Monsalat",
     "Before victory, accept the thief's gift on your first visit. Costs 5 reputation."}, // SAC5D
    {133,27,"Temple NE of Muwanza",
     "After victory, bring Zepyulos, Euros, Notos and Boleas. You keep all four."}, // SB6C0
    {134,6,"Hidden Kal Robst NW of Zenobia",
     "After victory, before clearing Malano and without Tristan, answer No when asked if you plan to rule."}, // S92FE
    {135,13,"Bel Chelry",
     "Before victory, visit without the Key of Destiny and below 65 reputation. Accept the thief's cut. Costs 5 rep."}, // S9E71
    {136,5,"Valparine",
     "After forgiving Deneb, visit without a Golden Bough and agree to help her. Costs 5 reputation."}, // S90BC
    {137,9,"Hidden temple S of Somyul",
     "Before victory, visit Somyul with at least 45 reputation and 55 Lord ALI, then visit the temple."}, // S9836
    {138,27,"Bujunbulla",
     "Return after victory."}, // SB666
    {139,23,"Hidden Mislata S of Mattle",
     "Return after victory."}, // SAFB3
    {140,27,"Dallu Sarram",
     "Visit before victory."}, // SB58A
    {140,27,"Kalishinpi",
     "Sell the jewel here before victory. After victory, visit Dallu Sarram, then buy it back here for 150,000 Goth."}, // SB62C
    {141,18,"Hidden Aliabard N of Hilzabard",
     "After victory, trade Mercury, also called Quicksilver."}, // SA816
    {142,16,"Shangrila",
     "After victory, trade the Gem of Doun, Olden Orb and Gem of Truth together."}, // SA314
    {143,13,"Malano",
     "Return to the captured enemy headquarters after victory."}, // S9D31
    {143,25,"Segejin",
     "Return after victory."}, // SB306
    {144,19,"Ramoto",
     "After victory, show both the Gem of Doun and the Olden Orb."}, // SA8F0
    {145,20,"Orappa",
     "First visit before victory with less than 55 reputation."}, // SAA6C
    {146,14,"Valhalla",
     "Return after victory with less than 36 reputation. Accept the gift at a cost of 3 reputation."}, // SA01C
    {147,20,"Orappa",
     "First visit before victory with at least 55 reputation."}, // SAA59
    {148,26,"Ohbia",
     "Return after victory."}, // SB478
    {149,28,"Hidden Yaunde N of Mubandakah",
     "Return after victory if Galf did not join your army."}, // SB80E
    {150,28,"Hidden Gibbot N of Inohngo",
     "After victory without recruiting Galf, visit below 36 reputation. Accept the gift at a cost of 5 reputation."}, // SB7CC
    {151,9,"Hidden Anglem NE of Rimorge",
     "After victory, bring a Sentoul Demon. Refuse the money and staff, then accept the stone."}, // S97B1
    {152,9,"Hidden Anglem NE of Rimorge",
     "After victory, bring a Sentoul Demon. Refuse the money, then accept the staff."}, // S97A7
    {152,15,"Kander Hall",
     "Return to the captured enemy headquarters after victory."}, // SA17D
    {152,28,"Hidden Powant Noal",
     "Recruit Galf. After victory, go north of Mubandakah. Get the staff, ring and Blood Kiss for 5 reputation."}, // SB868
    {153,1,"Valna",
     "After victory, bring the Book of the Dead and trade it for the ring."}, // S8A48
    {153,27,"Dallu Sarram",
     "After victory, trade the Dragon's Jewel for the ring."}, // SB599
    {153,28,"Hidden Powant Noal",
     "Recruit Galf. After victory, go north of Mubandakah. Get the staff, ring and Blood Kiss for 5 reputation."}, // SB868
    {154,24,"Gyunpyol",
     "Visit for the first time with less than 26 reputation."}, // SB162
    {154,28,"Hidden Gibbot N of Inohngo",
     "Recruit Galf. Return after victory with less than 36 reputation. Costs 5 reputation."}, // SB7EA
    {154,28,"Hidden Powant Noal",
     "Recruit Galf. After victory, go north of Mubandakah. Get the staff, ring and Blood Kiss for 5 reputation."}, // SB868
    {155,24,"Pillary",
     "Visit for the first time with at least 75 reputation."}, // SB14D
    {155,25,"Chilfa",
     "After victory, bring the Star of Heroes with Lord ALI of 70 or more. Either answer gives one crown."}, // SB28B / SB2A2
    {155,25,"Chilfa",
     "After victory, trade all 12 Zodiac stones for 99 crowns. Visit again if offered a single crown first."}, // SB2A7
    {156,5,"Baljib",
     "After refusing to forgive Deneb, accept a pumpkin here."}, // S9157
    {157,13,"Mon Bizoh",
     "After victory, agree to avenge the son."}, // S9EB4
    {157,24,"Elsmiya",
     "Visit for the first time with 25 to 35 reputation."}, // SB177
    {158,13,"Mon Bizoh",
     "Before victory, send a unit other than the Lord's. Agree to avenge the daughter."}, // S9E8B
    {158,16,"Montrosa",
     "Visit before victory with Canopus in your army."}, // SA3B3
    {158,24,"Urangelz",
     "Visit for the first time with 55 to 65 reputation."}, // SB1B9
    {158,27,"Temple NE of Muwanza",
     "Visit the temple before victory."}, // SB6B1
    {163,27,"Temple NW of Mupan",
     "Visit the temple before victory."}, // SB6DF
    {168,24,"Temple N of Kausauften",
     "Visit the temple for the first time with 45 to 55 reputation."}, // SB200
    {170,14,"Mohnso",
     "Visit before victory."}, // SA0B3
    {171,20,"Ochiwalong",
     "After victory, trade the Tome of Myths."}, // SAADA
    {179,6,"Hidden temple N of Fillia",
     "Visit the hidden temple before victory."}, // S93A3
    {179,13,"Hidden Sharmony NW of Mantova",
     "Before victory, agree that the walls around Malano are a problem."}, // S9EE2
    {183,5,"Valparine",
     "Forgive Deneb, then bring her the Golden Bough. You get the item even if she does not join."}, // S90DD / S9100
    {184,1,"Hidden temple N of Svastpoli",
     "Visit the hidden temple for the first time. It works before or after victory."}, // S8C6D
    {185,12,"Hidden Kalyao SW of Shik'Ahny",
     "Before victory, hear the clue at Wan Kayo. Visit Kalyao with the Star of Heroes and at least 50 reputation."}, // S9C3D
    {186,21,"Creun",
     "Return after victory with at least 70 reputation."}, // SAB8B
    {187,20,"Boss victory",
     "Defeat Previa with Tristan in your army and at least 65 reputation."}, // SAA3D
    {188,6,"Temple SE of Elrangen",
     "After victory, bring the Tablet of Yaru."}, // S937B
    {189,18,"Temple N of Kahrngarn",
     "After victory, bring the Tablet of Yaru."}, // SA864
    {190,9,"Hidden Ajan S of Alkyshon",
     "After victory, bring the Tablet of Yaru."}, // S97D0
    {191,27,"Hidden temple W of Dallu Sarram",
     "After victory, bring the Tablet of Yaru."}, // SB704
    {192,7,"Hidden temple NW of Taljin",
     "After victory, bring the Tablet of Yaru."}, // S94DA
    {193,9,"Somyul",
     "Trade the Golden Beehive here before victory. Return after victory and trade a Ginger Cake for Pearl."}, // S96CD
    {194,13,"Hidden Sanbelnar E of Bolon Ya",
     "After victory, bring the Tablet of Yaru."}, // S9F1C
    {195,25,"Hidden temple E of Fidelin",
     "After victory, bring the Tablet of Yaru."}, // SB3A7
    {196,16,"Hidden temple N of Shellmat",
     "After victory, bring the Tablet of Yaru."}, // SA40F
    {197,4,"Hidden temple SE of Elsrum",
     "After victory, bring the Tablet of Yaru."}, // S9061
    {198,19,"Hidden temple W of Uore Ai",
     "After victory, bring the Tablet of Yaru."}, // SAA13
    {199,14,"Temple E of Valhalla",
     "After victory, bring the Tablet of Yaru."}, // SA130
};
