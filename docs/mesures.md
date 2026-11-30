# Mesures : décharge de la batterie du CoreInk (2026-11-30)

Copie brute du journal de la décharge lancée le 29 novembre 2026 vers 23 h 20
et relevée sur USB le 30 novembre 2026 à 6 h 30 (application
`test/board/discharge`, vérification M6 de `docs/verifications-carte.md`).
Sert à calibrer les seuils de l'indicateur de batterie (CST-11,
`docs/EINK.md`, section 12).

## Paramètres du test

| Paramètre | Valeur |
|---|---|
| Application | `test/board/discharge` (`main/discharge.c`), commit du dépôt `b014c1e` |
| Carte | M5Stack CoreInk |
| Départ | batterie chargée (4 301 mV lus sur USB juste avant), USB débranché, décharge lancée par appui sur la molette (GPIO 38) |
| Charge | Wi-Fi en balayage continu des canaux (mode STA, économie d'énergie coupée), 2 tâches occupant les 2 cœurs, CPU à 240 MHz |
| Cadence | 1 mesure par minute (60 s) |
| Mesure au repos | charge coupée (Wi-Fi arrêté), 3 s d'attente, puis moyenne de 16 lectures espacées de 5 ms |
| Mesure en charge | charge reprise, 2 s d'attente, puis moyenne de 16 lectures espacées de 5 ms |
| Fin | tension au repos < 3300 mV (extinction par GPIO 12 seul à l'époque, inefficace : voir Observations), ou 720 mesures (12 h) |
| Stockage | journal en flash (NVS), réécrit à chaque mesure |
| Résultat | 175 mesures, fin « seuil atteint » : environ 2 h 55 de décharge |
| Relevé | USB, 115200 bauds, 70 s d'enregistrement (le journal y figure deux fois, identique) |
| Courant de décharge | non mesuré ; environ 120 mA attendus, soit ~350 mAh en 2 h 55 pour une batterie de 390 mAh |

Colonnes du CSV : minute ; tension au repos (mV) ; tension en charge (mV).
Les tensions sont celles que lit la carte (pont 25,1 / 5,1, ADC étalonné
par ESP-IDF), qui lit environ 2,5 % trop haut (4,30 V sur USB pour 4,2 V).

## Observations

- **Extinction manquée.** Au seuil, l'application a mis le GPIO 12 à 0 sur
  batterie, mais la carte ne s'est pas éteinte : l'écran affichait le matin
  « DÉCHARGE / FINIE SUR USB », message dessiné seulement quand la carte est
  encore alimentée après l'extinction. Elle a donc continué à consommer
  (processeur à 240 MHz en attente), et la batterie est sans doute descendue
  jusqu'à la coupure de sa protection. Cause établie depuis (essais M7, N1
  à N4, `docs/coreink.md`, section 3, « À retenir pour l'extinction ») : le
  GPIO 12 à 0 ne coupe pas la carte tant que l'ESP32 tourne ; la BM8563 est
  hors de cause. L'application éteint désormais par `power_off` (GPIO 12 à
  0, puis veille profonde), qui coupe la carte sur batterie.
- **Fin de courbe.** La tension tombe vite sous 3,7 V : 3 737 mV à la
  160e minute, 3 230 mV à la 175e.

## Analyse : seuils de l'indicateur (CST-11)

La durée totale (175 min, jusqu'à 3 300 mV au repos) vaut 100 % ; la
consommation est à peu près constante. Tension au repos :

| Niveau restant | Minute | Repos (mV) | En charge (mV) | Seuil retenu |
|---|---|---|---|---|
| 66 % | 58 (un tiers) | 3 997 | 3 954 | `CST_BATTERY_66_MV` = 4 000 |
| 33 % | 117 (deux tiers) | 3 834 | 3 791 | `CST_BATTERY_33_MV` = 3 830 |
| 10 % | 158 (90 %) | 3 750 | 3 705 | `CST_BATTERY_10_MV` = 3 750 |

Seuils provisoires d'avant : 3 970, 3 870 et 3 790 mV. Réserves : la
décharge à ~120 mA est bien plus rapide que l'usage réel (quelques mA), ce
qui abaisse un peu la courbe ; à l'usage, « moins de 10 % » laisse donc
plutôt plus de temps que prévu. En veille et en décompte, la carte lit la
tension presque à vide, comme la colonne « repos ».

## Données brutes

```csv
# mesures : 175, fin : seuil atteint, une mesure par minute
minute;repos_mV;charge_mV
1;4263;4213
2;4255;4207
3;4247;4204
4;4238;4201
5;4236;4196
6;4227;4190
7;4222;4184
8;4217;4178
9;4209;4173
10;4207;4167
11;4205;4160
12;4198;4153
13;4192;4148
14;4189;4147
15;4183;4144
16;4176;4142
17;4172;4139
18;4167;4138
19;4161;4132
20;4153;4129
21;4149;4118
22;4145;4115
23;4143;4108
24;4143;4104
25;4142;4100
26;4141;4099
27;4134;4090
28;4132;4086
29;4127;4084
30;4119;4076
31;4115;4074
32;4109;4071
33;4101;4064
34;4096;4058
35;4090;4049
36;4086;4043
37;4082;4036
38;4075;4031
39;4074;4030
40;4067;4022
41;4062;4019
42;4057;4016
43;4051;4016
44;4045;4016
45;4038;4014
46;4035;4011
47;4031;4006
48;4028;4001
49;4019;3994
50;4017;3986
51;4016;3982
52;4016;3977
53;4015;3972
54;4013;3969
55;4010;3964
56;4005;3960
57;4000;3957
58;3997;3954
59;3987;3951
60;3981;3949
61;3978;3940
62;3972;3939
63;3967;3933
64;3965;3924
65;3961;3925
66;3960;3921
67;3957;3917
68;3955;3908
69;3952;3910
70;3948;3905
71;3945;3900
72;3941;3897
73;3937;3895
74;3935;3893
75;3932;3893
76;3927;3891
77;3922;3891
78;3917;3889
79;3919;3885
80;3914;3883
81;3904;3882
82;3906;3879
83;3901;3875
84;3902;3873
85;3896;3868
86;3895;3863
87;3892;3862
88;3892;3859
89;3892;3853
90;3891;3848
91;3890;3850
92;3889;3847
93;3887;3844
94;3885;3838
95;3884;3839
96;3883;3836
97;3880;3833
98;3880;3833
99;3871;3828
100;3873;3828
101;3866;3825
102;3866;3825
103;3862;3822
104;3862;3821
105;3858;3820
106;3855;3816
107;3850;3810
108;3852;3811
109;3847;3810
110;3849;3806
111;3844;3808
112;3842;3801
113;3840;3803
114;3838;3798
115;3839;3793
116;3836;3793
117;3834;3791
118;3834;3793
119;3831;3790
120;3831;3789
121;3828;3786
122;3826;3783
123;3827;3778
124;3826;3779
125;3824;3778
126;3825;3776
127;3822;3774
128;3820;3772
129;3819;3772
130;3813;3770
131;3812;3769
132;3812;3769
133;3808;3769
134;3806;3769
135;3805;3769
136;3802;3768
137;3796;3767
138;3795;3767
139;3791;3765
140;3792;3762
141;3790;3760
142;3786;3756
143;3784;3756
144;3784;3751
145;3776;3748
146;3774;3745
147;3771;3743
148;3769;3740
149;3769;3733
150;3769;3727
151;3768;3723
152;3766;3719
153;3764;3715
154;3760;3711
155;3758;3711
156;3754;3709
157;3751;3707
158;3750;3705
159;3745;3701
160;3737;3697
161;3731;3695
162;3733;3690
163;3727;3687
164;3720;3678
165;3710;3666
166;3702;3656
167;3688;3642
168;3663;3631
169;3641;3599
170;3616;3566
171;3572;3518
172;3518;3476
173;3462;3409
174;3384;3324
175;3230;3162
```
