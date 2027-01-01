// Made from docs/DPV-Defaults-Master.xlsx by tools/dpv-list/make_list.py. Change that file, not this one.
#ifndef DpvList_h
#define DpvList_h

#include "DpvDefaults.h"

static const DpvDefault DPV_LIST[] = {
    // id, maker, name, battery, cells, Wh, {single, doubles} of: cruise W, max W, and tenths of Wh/100 m at cruise and at max
    {1, "Dive-X", "Cuda 400+", BatteryNimh, 34, 342, {206, 268}, {1061, 1071}, {75, 98}, {216, 236}},
    {2, "Dive-X", "Cuda 650+", BatteryNimh, 34, 439, {193, 249}, {1078, 1109}, {70, 91}, {217, 247}},
    {3, "Dive-X", "Cuda 650", BatteryNimh, 34, 525, {193, 249}, {928, 955}, {70, 91}, {191, 217}},
    {4, "Dive-X", "Sierra 16", BatteryNimh, 20, 264, {245, 325}, {454, 439}, {89, 118}, {139, 149}},
    {5, "DSS", "Cuda Fury", BatteryLithium, 12, 1154, {501, 508}, {1075, 1090}, {132, 143}, {201, 229}},
    {6, "DSS", "SuperSierra", BatteryLithium, 6, 1099, {249, 316}, {514, 512}, {91, 115}, {154, 171}},
    {7, "Gavin", "Gavin Short", BatteryLeadAcid, 12, 250, {347, 371}, {500, 491}, {126, 135}, {142, 155}},
    {8, "Halcyon", "Halcyon R14", BatteryNimh, 22, 302, {259, 260}, {259, 260}, {94, 98}, {88, 98}},
    {9, "Halcyon", "Halcyon T16", BatteryNimh, 22, 371, {314, 386}, {393, 419}, {114, 141}, {115, 128}},
    {10, "Hollis", "Hollis H160", BatteryNimh, 20, 330, {268, 295}, {483, 465}, {98, 108}, {125, 137}},
    {11, "Hollis", "Hollis H320", BatteryLithium, 12, 817, {200, 250}, {1881, 1889}, {73, 91}, {391, 436}},
    {12, "Logic Dive Gear", "Genesis 600", BatteryLithium, 16, 565, {165, 241}, {979, 1015}, {60, 88}, {189, 233}},
    {13, "Logic Dive Gear", "Genesis 1240", BatteryLithium, 16, 789, {165, 241}, {1001, 1037}, {60, 88}, {189, 233}},
    {14, "Oceanic", "Oceanic Mako", BatteryLeadAcid, 12, 251, {219, 247}, {222, 247}, {83, 104}, {84, 104}},
    {15, "SeaDoo", "SeaDoo GTI", BatteryLeadAcid, 6, 98, {215, 216}, {215, 216}, {121, 135}, {121, 135}},
    {16, "Submerge", "Magnus", BatteryLithium, 12, 746, {253, 387}, {919, 902}, {92, 141}, {194, 211}},
    {17, "Submerge", "Minnus 1.0", BatteryLithium, 7, 562, {309, 378}, {652, 663}, {113, 138}, {149, 166}},
    {18, "Submerge", "N19", BatteryNimh, 20, 385, {304, 364}, {465, 471}, {111, 133}, {125, 141}},
    {19, "Submerge", "UV-26", BatteryLeadAcid, 12, 623, {324, 362}, {513, 538}, {118, 132}, {133, 155}},
    {20, "Submerge", "UV-26 Venom", BatteryLeadAcid, 12, 623, {278, 311}, {489, 513}, {101, 113}, {130, 152}},
    {21, "Submerge", "Viper 30", BatteryLithium, 7, 786, {287, 374}, {673, 673}, {105, 136}, {164, 188}},
    {22, "Torpedo", "Torpedo 2000", BatteryLeadAcid, 6, 152, {265, 266}, {265, 266}, {139, 155}, {139, 155}},
    {23, "Submerge", "UV-18", BatteryLeadAcid, 12, 288, {324, 362}, {513, 538}, {118, 132}, {133, 155}},
    {24, "Submerge", "UV-40", BatteryLithium, 7, 1179, {287, 374}, {673, 673}, {105, 136}, {164, 188}},
    {25, "Submerge", "Viper 20", BatteryLithium, 7, 524, {287, 374}, {673, 673}, {105, 136}, {164, 188}},
    {26, "Submerge", "Minnus Traveler", BatteryNimh, 20, 304, {304, 364}, {465, 471}, {111, 133}, {125, 141}},
    {27, "Submerge", "Minnus 1.5", BatteryLithium, 7, 843, {309, 378}, {652, 663}, {113, 138}, {149, 166}},
    {28, "Submerge", "Minnus 2.0", BatteryLithium, 7, 1124, {309, 378}, {652, 663}, {113, 138}, {149, 166}},
    {29, "Dive-X", "BlackTip Travel 5Ah", BatteryLithium, 10, 180, {216, 310}, {1286, 1292}, {79, 113}, {295, 329}},
    {30, "Dive-X", "BlackTip Travel 9Ah", BatteryLithium, 10, 324, {214, 307}, {1215, 1220}, {78, 112}, {279, 311}},
    {31, "Dive-X", "BlackTip Travel 12Ah", BatteryLithium, 10, 432, {211, 302}, {1200, 1205}, {77, 110}, {276, 307}},
    {32, "Dive-X", "BlackTip Tech 9Ah", BatteryLithium, 10, 324, {214, 307}, {1215, 1220}, {78, 112}, {279, 311}},
    {33, "Dive-X", "BlackTip Tech 12Ah", BatteryLithium, 10, 432, {211, 302}, {1200, 1205}, {77, 110}, {276, 307}},
    {34, "Dive-X", "BlackTip Expl 9Ah", BatteryLithium, 10, 648, {210, 302}, {1196, 1202}, {77, 110}, {275, 306}},
    {35, "Dive-X", "BlackTip Expl 12Ah", BatteryLithium, 10, 864, {207, 298}, {1178, 1184}, {76, 108}, {271, 302}},
    {36, "Dive-X", "Cuda PTB", BatteryLithium, 10, 432, {198, 242}, {648, 648}, {72, 88}, {144, 163}},
};
static const int DPV_LIST_COUNT = sizeof(DPV_LIST) / sizeof(DPV_LIST[0]);

#endif
