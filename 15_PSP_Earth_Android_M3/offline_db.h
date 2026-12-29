#ifndef OFFLINE_DB_H
#define OFFLINE_DB_H

typedef struct {
    const char *cat;
    const char *name;
    float lat;
    float lon;
    float dist;
    int elev_m;
} OfflinePlace;

static const OfflinePlace G_DB_PLACES[] = {
    /* Kategorie 1: Oberbayern & Heimatregion */
    { "Oberbayern", "Haiming am Inn (Zentrum)",  48.2140f, 12.8250f, 1.007f, 430 },
    { "Oberbayern", "Inn-Salzach-Muendung",      48.2095f, 12.9285f, 1.007f, 344 },
    { "Oberbayern", "Burg zu Burghausen (1051m)",48.1570f, 12.8310f, 1.007f, 420 },
    { "Oberbayern", "Altoetting Kapellplatz",    48.2265f, 12.6765f, 1.008f, 403 },
    { "Oberbayern", "Marktl am Inn",             48.2535f, 12.8425f, 1.008f, 368 },
    { "Oberbayern", "Simbach / Braunau am Inn",  48.2610f, 13.0280f, 1.009f, 350 },
    { "Oberbayern", "Muehldorf am Inn",          48.2455f, 12.5230f, 1.010f, 384 },
    { "Oberbayern", "Wasserburg am Inn",         48.0605f, 12.2315f, 1.010f, 427 },
    { "Oberbayern", "Chiemsee / Herrenchiemsee", 47.8680f, 12.4020f, 1.015f, 518 },
    { "Oberbayern", "Rosenheim Zentrum",         47.8560f, 12.1280f, 1.015f, 446 },
    { "Oberbayern", "Muenchen Marienplatz",      48.1374f, 11.5755f, 1.018f, 519 },
    { "Oberbayern", "Flughafen Muenchen (MUC)",  48.3538f, 11.7861f, 1.018f, 453 },

    /* Kategorie 2: Alpen, Gipfel & Seen */
    { "Alpen",      "Watzmann (2713 m)",         47.5542f, 12.9222f, 1.012f, 2713 },
    { "Alpen",      "Koenigssee / St. Barthol.", 47.5455f, 12.9715f, 1.012f, 603 },
    { "Alpen",      "Zugspitze (2962 m)",        47.4211f, 10.9853f, 1.012f, 2962 },
    { "Alpen",      "Grossglockner (3798 m)",    47.0742f, 12.6947f, 1.015f, 3798 },
    { "Alpen",      "Salzburg Festung",          47.7950f, 13.0475f, 1.015f, 540 },
    { "Alpen",      "Innsbruck / Nordkette",     47.2692f, 11.4041f, 1.018f, 574 },
    { "Alpen",      "Matterhorn (4478 m)",       45.9766f,  7.6585f, 1.015f, 4478 },
    { "Alpen",      "Mont Blanc (4808 m)",       45.8326f,  6.8652f, 1.015f, 4808 },
    { "Alpen",      "Bodensee / Lindau",         47.5450f,  9.6840f, 1.022f, 395 },
    { "Alpen",      "Gardasee / Sirmione",       45.4920f, 10.6060f, 1.022f, 65 },

    /* Kategorie 3: Deutschland & Europa */
    { "Europa",     "Berlin Brandenburger Tor",  52.5163f, 13.3777f, 1.020f, 34 },
    { "Europa",     "Hamburg Hafen / Elbphil.",  53.5413f,  9.9841f, 1.020f, 6 },
    { "Europa",     "Koeln Dom / Rhein",         50.9413f,  6.9583f, 1.020f, 53 },
    { "Europa",     "Frankfurt Skyline (FRA)",   50.1109f,  8.6821f, 1.022f, 112 },
    { "Europa",     "Wien Stephansdom / Donau",  48.2082f, 16.3738f, 1.020f, 171 },
    { "Europa",     "Zuerich Zentrum / See",     47.3769f,  8.5417f, 1.020f, 408 },
    { "Europa",     "Paris Eiffelturm",          48.8584f,  2.2945f, 1.018f, 35 },
    { "Europa",     "London Big Ben / Themse",   51.5007f, -0.1246f, 1.018f, 11 },
    { "Europa",     "Rom Kolosseum",             41.8902f, 12.4922f, 1.018f, 21 },
    { "Europa",     "Venedig Markusplatz",       45.4342f, 12.3388f, 1.015f, 2 },

    /* Kategorie 4: Weltwunder & Metropolen */
    { "Welt",       "Mount Everest (8848 m)",    27.9881f, 86.9250f, 1.025f, 8848 },
    { "Welt",       "New York / Manhattan",      40.7128f,-74.0060f, 1.022f, 10 },
    { "Welt",       "San Francisco Golden Gate", 37.8199f,-122.4783f,1.020f, 67 },
    { "Welt",       "Grand Canyon Skywalk",      36.0122f,-113.8112f,1.025f, 1450 },
    { "Welt",       "Pyramiden von Gizeh",       29.9792f, 31.1342f, 1.018f, 60 },
    { "Welt",       "Dubai Burj Khalifa",        25.1972f, 55.2744f, 1.018f, 5 },
    { "Welt",       "Tokio / Shibuya",           35.6595f,139.7004f, 1.022f, 40 },
    { "Welt",       "Mount Fuji (3776 m)",       35.3606f,138.7274f, 1.022f, 3776 },
    { "Oberbayern", "Trostberg an der Alz",      48.0275f, 12.5560f, 1.009f, 488 },
    { "Oberbayern", "Passau Dreifluesseeck",     48.5735f, 13.4750f, 1.010f, 305 },
    { "Oberbayern", "Schloss Neuschwanstein",    47.5576f, 10.7498f, 1.012f, 965 },
    { "Alpen",      "Flughafen Salzburg (SZG)",  47.7933f, 13.0043f, 1.012f, 430 },
    { "Alpen",      "Flughafen Innsbruck (INN)", 47.2602f, 11.3440f, 1.012f, 581 },
    { "Alpen",      "Kitzbuehel / Hahnenkamm",  47.4464f, 12.3919f, 1.014f, 1712 },
    { "Alpen",      "Achensee / Pertisau",       47.4410f, 11.7010f, 1.014f, 929 },
    { "Alpen",      "Dachstein Gletscher",       47.4750f, 13.6055f, 1.015f, 2995 },
    { "Europa",     "CERN Genf / Teilchenbeschl.",46.2330f, 6.0557f, 1.018f, 435 },
    { "Europa",     "Kap Arkona / Ruegen",       54.6768f, 13.4375f, 1.018f, 45 },
    { "Welt",       "Cape Canaveral / NASA",     28.3922f,-80.6077f, 1.020f, 3 },
    { "Welt",       "ISS Bodenstation Kourou",    5.1673f,-52.6832f, 1.022f, 14 },
    { "Welt",       "Rio de Janeiro Cristo",    -22.9519f,-43.2105f, 1.022f, 710 },
    { "Welt",       "Sydney Opera House",       -33.8568f,151.2153f, 1.020f, 4 }
};
#define DB_PLACE_COUNT 42

#endif
