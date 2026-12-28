// =====================================================================
//  Kastje voor de P2000-spreker: eerdere print (103,5 x 60 mm) met ESP, PCM5102 en buck
//  De versterker (AK170) heeft een eigen behuizing en staat bij de speakers.
//  Printen: PETG, zonder support. Bak met de bodem op het bed, deksel op zijn kop.
//  x = van links naar rechts, y = van voor naar achter.
//  Voor: 3 leds en lichtsensor. Achter: USB, audio en 12V naar de versterker.
//  Rechts: voeding, zekering en IN/UIT 1 en 2.
// =====================================================================

/* [Algemeen] */
wand  = 2.4;
bodem = 3;
r_hoek = 4;
oor_gat = 4.5;    // ophangogen

/* [Print. Achter de schroefklemmen steekt het kastje uit, daar buigen de draden] */
bx = 115; by = 73; hoog = 40;
uit_x = 66;       // vanaf hier steekt hij uit
uit_d = 24;       // zo ver
print = [9, 12, 103.5, 60];
print_dik  = 1.6;
print_poot = 5;   // ruimte voor de soldeerkant
audio_gat = 11.5; // stekker van de audiokabel
audio_z   = 6.6;  // midden van de jack boven de print. Module op voetjes in plaats van gesoldeerd: 12.6
dc_gat    = 12;   // chassisdeel DC-plug, meet je eigen exemplaar
zek_gat   = 12.6; // zekeringhouder met schroefdraad M12
amp_kabel = 8.5;  // 12V-kabel naar de versterker
inuit_gat = 6;
ldr_gat   = 5.4;
led_gat   = 3.2;

/* [Welk deel] */
deel = "alles";   // [alles, bak, deksel, open, controle]

$fn = 48; e = 0.01;
H = bodem + hoog;
pgat = [[3.6, 3.6], [99.9, 3.6], [3.6, 56.4], [99.9, 56.4]];     // schroefgaten van de print
hoeken  = [[4, 4], [bx - 4, 4], [4, by - 4], [bx - 4, by + uit_d - 4]];
echo(str("Buitenmaat ", bx + 2*wand + 28, " x ", by + uit_d + 2*wand, " x ", H + bodem, " mm"));

module vorm(m) { offset(m) { square([bx, by]); translate([uit_x, 0]) square([bx - uit_x, by + uit_d]); } }
module blok(m, h, r) { linear_extrude(h) offset(r) offset(-r) vorm(m); }

module palen(lijst, h) {  // schroefpalen, vast aan de wand
    intersection() {
        blok(e, bodem + h, r_hoek - 1);
        for (p = lijst) translate([p[0], p[1], bodem - e]) difference() {
            hull() {
                cylinder(d = 8, h = h);
                translate([p[0] < 20 ? -4 : 0, p[1] < 20 ? -4 : 0, 0]) cube([4, 4, h]);
            }
            translate([0, 0, h - 14]) cylinder(d = 2.6, h = 20);
        }
    }
}

module oren(x1, x2, ys) {
    for (x = [x1 - 6, x2 + 6], y = ys) hull() {
        translate([x, y, 0]) cylinder(d = 14, h = 4);
        translate([x < 0 ? -wand : x2 - 1, y - 11, 0]) cube([1, 22, 4]);
    }
}
module oorgaten(x1, x2, ys) { for (x = [x1 - 6.5, x2 + 6.5], y = ys) translate([x, y, -1]) cylinder(d = oor_gat, h = 9); }

module gat_y(x, y, z, d) { translate([x, y - 1, z]) rotate([-90, 0, 0]) cylinder(d = d, h = wand + 2); }
module gat_x(x, y, z, d) { translate([x - 1, y, z]) rotate([0, 90, 0]) cylinder(d = d, h = wand + 2); }

zp = bodem + print_poot + print_dik;                 // bovenkant van de print

module bak() {
    difference() {
        union() { blok(wand, H, r_hoek); oren(-wand, bx + wand, [20, 58]); }
        translate([0, 0, bodem]) blok(0, H, r_hoek - 1);
        oorgaten(-wand, bx + wand, [20, 58]);
        // voor: led 1, led 2, led versterker, lichtsensor
        for (x = [46, 56, 66]) gat_y(x, -wand, bodem + 30, led_gat);
        gat_y(80, -wand, bodem + 30, ldr_gat);
        // achter: USB, audio en 12V naar de versterker
        translate([print[0] + 21 - 9, by - 1, zp + 6.5]) cube([18, wand + 2, 12]);
        gat_y(print[0] + 42.5, by, zp + audio_z, audio_gat);
        gat_y(print[0] + 89.6, by + uit_d, zp + 5, amp_kabel);
        // rechts: voeding, zekering, IN/UIT 1 en 2
        gat_x(bx, by + 9, bodem + 28, dc_gat);
        gat_x(bx, 44, bodem + 29.5, zek_gat);
        for (y = [18, 28]) gat_x(bx, y, bodem + 30, inuit_gat);
        // links: lucht
        for (i = [0:4]) translate([-wand - 1, 26 + i*6, bodem + 10]) cube([wand + 2, 2.4, 18]);
    }
    for (g = pgat) translate([print[0] + g[0], print[1] + g[1], bodem - e]) difference() {
        cylinder(d1 = 9, d2 = 7, h = print_poot + e);
        translate([0, 0, 0.6]) cylinder(d = 2.6, h = 9);
    }
    palen(hoeken, hoog);
}

module dekselvorm(h0, lijst) {
    difference() {
        union() {
            translate([0, 0, h0]) blok(wand, bodem, r_hoek);
            difference() {                           // rand die in de bak valt
                translate([0, 0, h0 - 3]) blok(-0.3, 3 + e, r_hoek - 1);
                translate([0, 0, h0 - 4]) blok(-1.9, 4 - e, r_hoek - 1);
                for (p = lijst) translate([p[0], p[1], h0 - 4]) cube([10, 10, 8 - 2*e], center = true);
            }
        }
        for (p = lijst) translate([p[0], p[1], h0 - 5]) {
            cylinder(d = 3.4, h = 20);
            translate([0, 0, 5 + bodem - 1.8]) cylinder(d1 = 3.4, d2 = 7, h = 1.8 + e);
        }
    }
}
module sleuven(x, y, n, l, h0) {
    for (i = [0:n - 1]) translate([x + i*6, y, h0 - 1]) hull() for (j = [0, l]) translate([0, j, 0]) cylinder(d = 2.4, h = 9, $fn = 20);
}
module opschrift(x, y, h0, t) {
    translate([x, y, h0 + bodem - 0.6]) linear_extrude(2) text(t, size = 8, halign = "center", valign = "center", font = "DejaVu Sans:style=Bold");
}
module deksel() {
    difference() { dekselvorm(H, hoeken); sleuven(36, 34, 9, 24, H); opschrift(bx/2, 20, H, "P2000 SPREKER"); }
}
module onderdelen() {             // alleen om te bekijken en te controleren
    color("#1f7a45") translate([print[0], print[1], bodem + print_poot + 0.05]) cube([print[2], print[3], print_dik]);
    translate([print[0], print[1], zp + 0.05]) {
        color("#333") translate([9.5, 34, 8]) cube([24, 25.5, 6]);                        // ESP op voetjes
        color("#6a2fa0") translate([37.1, 42.6, 2.5]) cube([32, 17, 1.6]);                // PCM5102
        color("#222") translate([39, 45, 4.1]) cube([7, 15, 5]);                          // de jack
        color("#1f8a3a") translate([41.5, 25.7, 2.5]) cube([20.1, 11, 6]);                // buck
        color("#2a9d4a") for (x = [73, 85]) translate([x, 50, 0]) cube([10.4, 9.8, 14]);  // schroefklemmen
        color("#222") translate([83, 40, 0]) cube([12, 5, 19]);                           // Q3
        color("#222") translate([38, 3.5, 0]) cube([55, 3, 14]);                          // stekkers met draad
        color("#222") translate([9.5, 15, 0]) cube([21, 11, 14]);                         // extra pinnen
        color("#222") for (p = [[67.5, 37], [66, 28.5]]) translate([p[0], p[1], 0]) cylinder(d = 6.5, h = 12);   // C1 en C2
    }
    color("#111") translate([bx - 22, by + 9, bodem + 28]) rotate([0, 90, 0]) cylinder(d = 11, h = 22);
    color("#111") translate([bx - 40, 44, bodem + 29.5]) rotate([0, 90, 0]) cylinder(d = 12, h = 40);
    color("#c33") for (x = [46, 56, 66]) translate([x, 0, bodem + 30]) rotate([-90, 0, 0]) cylinder(d = 3, h = 8);
}
if (deel == "alles") {
    bak(); translate([0, 230, H + bodem]) rotate([180, 0, 0]) deksel();
}
else if (deel == "bak") bak();
else if (deel == "deksel") translate([0, by + uit_d, H + bodem]) rotate([180, 0, 0]) deksel();
else if (deel == "open") { color("#3a3f47") bak(); onderdelen(); color("#3a3f47") translate([0, 0, 45]) deksel(); }
else if (deel == "controle") intersection() { union() { bak(); deksel(); } onderdelen(); }
