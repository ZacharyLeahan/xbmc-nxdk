// SPDX-License-Identifier: GPL-2.0-or-later
// Original Xbox Omega palettes and classic projectM presets. No shader or external texture dependency.
#pragma once

#include "MenuSounds.h"

namespace KODI::Xbox::Appearance
{
enum class Kind { Palette, MilkDrop, Sounds };

struct Pack
{
  const char* name;
  const char* description;
  const char* file;
  Kind kind;
  const char* data;
};

inline constexpr Pack packs[] = {
    {"Northern lights", "Deep spruce with mint highlights", "omega-north.xml", Kind::Palette,
     R"(<colors>
  <color name="primary_background">FF0C3A36</color>
  <color name="secondary_background">66373E79</color>
  <color name="dialog_tint">FF132226</color>
  <color name="button_focus">FF18775C</color>
  <color name="button_alt_focus">8018775C</color>
  <color name="selected">FF7DFAD4</color>
</colors>)"},
    {"Ember", "Deep aubergine with rust and gold", "omega-ember.xml", Kind::Palette,
     R"(<colors>
  <color name="primary_background">FF441B32</color>
  <color name="secondary_background">66361A63</color>
  <color name="dialog_tint">FF2E1922</color>
  <color name="button_focus">FFAF4224</color>
  <color name="button_alt_focus">80AF4224</color>
  <color name="selected">FFFFCE79</color>
</colors>)"},
    {"Prism bloom", "Rotating petals and a shifting cyan trail", "omega-prism.milk", Kind::MilkDrop,
     R"milk([preset00]
fRating=4
fDecay=0.966
bTexWrap=0
nWaveMode=7
fWaveAlpha=0
fWaveScale=3.4
fWaveSmoothing=0.62
bAdditiveWaves=1
wave_x=0.5
wave_y=0.5
wave_r=0.14
wave_g=0.78
wave_b=0.91
per_frame_1=rot=0.019*sin(time*0.45);
per_frame_2=wave_r=0.36+0.32*sin(time*0.7);
per_frame_3=wave_a=0;
per_pixel_1=zoom=1.02+0.017*sin(6*ang+rad*7-time);
shapecode_0_enabled=1
shapecode_0_sides=8
shapecode_0_thickOutline=0
shapecode_0_textured=0
shapecode_0_additive=0
shapecode_0_x=0.5
shapecode_0_y=0.5
shapecode_0_rad=3.6
shapecode_0_r=0.015
shapecode_0_g=0.012
shapecode_0_b=0.06
shapecode_0_a=1
shapecode_0_r2=0.025
shapecode_0_g2=0.01
shapecode_0_b2=0.17
shapecode_0_a2=1
shapecode_0_border_a=0
shapecode_1_enabled=1
shapecode_1_sides=6
shapecode_1_thickOutline=1
shapecode_1_additive=1
shapecode_1_x=0.5
shapecode_1_y=0.5
shapecode_1_rad=0.12
shapecode_1_r=0.15
shapecode_1_g=0.74
shapecode_1_b=0.92
shapecode_1_a=0.02
shapecode_1_r2=0.62
shapecode_1_g2=0.08
shapecode_1_b2=0.88
shapecode_1_a2=0.18
shapecode_1_border_r=0.17
shapecode_1_border_g=0.85
shapecode_1_border_b=1
shapecode_1_border_a=0.92
shape_1_per_frame1=ang=time*0.56;
shape_1_per_frame2=rad=0.13+0.05*min(bass,2);
shapecode_2_enabled=1
shapecode_2_sides=3
shapecode_2_thickOutline=1
shapecode_2_additive=1
shapecode_2_x=0.5
shapecode_2_y=0.5
shapecode_2_rad=0.05
shapecode_2_r=0.91
shapecode_2_g=0.32
shapecode_2_b=0.76
shapecode_2_a=0.1
shapecode_2_r2=0.98
shapecode_2_g2=0.15
shapecode_2_b2=0.46
shapecode_2_a2=0.21
shapecode_2_border_r=0.98
shapecode_2_border_g=0.64
shapecode_2_border_b=0.85
shapecode_2_border_a=1
shape_2_per_frame1=x=0.5+0.21*cos(time*1.12);
shape_2_per_frame2=y=0.5+0.21*sin(time*1.12);
shape_2_per_frame3=ang=-time*1.7;
shape_2_per_frame4=rad=0.045+0.03*min(treb,2);
wavecode_0_enabled=1
wavecode_0_samples=248
wavecode_0_bSpectrum=0
wavecode_0_bUseDots=0
wavecode_0_bDrawThick=1
wavecode_0_bAdditive=1
wavecode_0_scaling=1
wavecode_0_smoothing=0.4
wavecode_0_r=1
wavecode_0_g=1
wavecode_0_b=1
wavecode_0_a=1
wave_0_per_point1=t=sample*6.283185;
wave_0_per_point2=h=0.00000+0.24*sin(0.55*time);
wave_0_per_point3=u=t+0.16*time+0.06*sin(6*t-time+h);
wave_0_per_point4=d=0.245+0.098*cos(6*t+h)+0.047*sin(12*t+time+h)+0.037*min(2,bass)*sin(3*t+time)+0.066*value1;
wave_0_per_point5=x=0.5+d*cos(u)+0.02*cos(12*t+h);
wave_0_per_point6=y=0.5+1.21*d*sin(u)+0.02*sin(12*t+h);
wave_0_per_point7=r=0.55+0.44*sin(3*t+h+time);
wave_0_per_point8=g=0.62+0.36*sin(3*t+h+time+2.09);
wave_0_per_point9=b=0.92+0.08*sin(3*t+h+time+4.18);
wave_0_per_point10=a=0.86;
wavecode_1_enabled=1
wavecode_1_samples=248
wavecode_1_bSpectrum=0
wavecode_1_bUseDots=0
wavecode_1_bDrawThick=1
wavecode_1_bAdditive=1
wavecode_1_scaling=1
wavecode_1_smoothing=0.4
wavecode_1_r=1
wavecode_1_g=1
wavecode_1_b=1
wavecode_1_a=1
wave_1_per_point1=t=sample*6.283185;
wave_1_per_point2=h=1.57080+0.24*sin(0.55*time);
wave_1_per_point3=u=t+0.16*time+0.06*sin(6*t-time+h);
wave_1_per_point4=d=0.245+0.098*cos(6*t+h)+0.047*sin(12*t+time+h)+0.037*min(2,bass)*sin(3*t+time)+0.066*value1;
wave_1_per_point5=x=0.5+d*cos(u)+0.02*cos(12*t+h);
wave_1_per_point6=y=0.5+1.21*d*sin(u)+0.02*sin(12*t+h);
wave_1_per_point7=r=0.55+0.44*sin(3*t+h+time);
wave_1_per_point8=g=0.62+0.36*sin(3*t+h+time+2.09);
wave_1_per_point9=b=0.92+0.08*sin(3*t+h+time+4.18);
wave_1_per_point10=a=0.86;
wavecode_2_enabled=1
wavecode_2_samples=248
wavecode_2_bSpectrum=0
wavecode_2_bUseDots=0
wavecode_2_bDrawThick=1
wavecode_2_bAdditive=1
wavecode_2_scaling=1
wavecode_2_smoothing=0.4
wavecode_2_r=1
wavecode_2_g=1
wavecode_2_b=1
wavecode_2_a=1
wave_2_per_point1=t=sample*6.283185;
wave_2_per_point2=h=3.14159+0.24*sin(0.55*time);
wave_2_per_point3=u=t+0.16*time+0.06*sin(6*t-time+h);
wave_2_per_point4=d=0.245+0.098*cos(6*t+h)+0.047*sin(12*t+time+h)+0.037*min(2,bass)*sin(3*t+time)+0.066*value1;
wave_2_per_point5=x=0.5+d*cos(u)+0.02*cos(12*t+h);
wave_2_per_point6=y=0.5+1.21*d*sin(u)+0.02*sin(12*t+h);
wave_2_per_point7=r=0.55+0.44*sin(3*t+h+time);
wave_2_per_point8=g=0.62+0.36*sin(3*t+h+time+2.09);
wave_2_per_point9=b=0.92+0.08*sin(3*t+h+time+4.18);
wave_2_per_point10=a=0.86;
wavecode_3_enabled=1
wavecode_3_samples=248
wavecode_3_bSpectrum=0
wavecode_3_bUseDots=0
wavecode_3_bDrawThick=1
wavecode_3_bAdditive=1
wavecode_3_scaling=1
wavecode_3_smoothing=0.4
wavecode_3_r=1
wavecode_3_g=1
wavecode_3_b=1
wavecode_3_a=1
wave_3_per_point1=t=sample*6.283185;
wave_3_per_point2=h=4.71239+0.24*sin(0.55*time);
wave_3_per_point3=u=t+0.16*time+0.06*sin(6*t-time+h);
wave_3_per_point4=d=0.245+0.098*cos(6*t+h)+0.047*sin(12*t+time+h)+0.037*min(2,bass)*sin(3*t+time)+0.066*value1;
wave_3_per_point5=x=0.5+d*cos(u)+0.02*cos(12*t+h);
wave_3_per_point6=y=0.5+1.21*d*sin(u)+0.02*sin(12*t+h);
wave_3_per_point7=r=0.55+0.44*sin(3*t+h+time);
wave_3_per_point8=g=0.62+0.36*sin(3*t+h+time+2.09);
wave_3_per_point9=b=0.92+0.08*sin(3*t+h+time+4.18);
wave_3_per_point10=a=0.86;
)milk"},
    {"Solar tide", "Amber echoes around a moving blue core", "omega-solar.milk", Kind::MilkDrop,
     R"milk([preset00]
fRating=4
fDecay=0.956
bTexWrap=0
nWaveMode=5
fWaveAlpha=0
fWaveScale=5.2
fWaveSmoothing=0.48
wave_x=0.5
wave_y=0.5
wave_r=1
wave_g=0.46
wave_b=0.16
per_frame_1=rot=-0.018+0.011*cos(time*0.63);
per_frame_2=wave_g=0.46+0.26*sin(time);
per_frame_3=wave_a=0;
per_pixel_1=zoom=1.026+0.009*cos(rad*15-time*2);
shapecode_0_enabled=1
shapecode_0_sides=8
shapecode_0_thickOutline=0
shapecode_0_textured=0
shapecode_0_additive=0
shapecode_0_x=0.5
shapecode_0_y=0.5
shapecode_0_rad=3.6
shapecode_0_r=0.015
shapecode_0_g=0.012
shapecode_0_b=0.06
shapecode_0_a=1
shapecode_0_r2=0.13
shapecode_0_g2=0.01
shapecode_0_b2=0.035
shapecode_0_a2=1
shapecode_0_border_a=0
shapecode_1_enabled=1
shapecode_1_sides=32
shapecode_1_thickOutline=1
shapecode_1_x=0.5
shapecode_1_y=0.5
shapecode_1_rad=0.09
shapecode_1_r=0.04
shapecode_1_g=0.08
shapecode_1_b=0.37
shapecode_1_a=0.8
shapecode_1_r2=0.1
shapecode_1_g2=0.53
shapecode_1_b2=1
shapecode_1_a2=0.48
shapecode_1_border_r=1
shapecode_1_border_g=0.75
shapecode_1_border_b=0.35
shapecode_1_border_a=1
shape_1_per_frame1=x=0.5+0.12*cos(time*0.9);
shape_1_per_frame2=y=0.5+0.085*sin(time*1.8);
shape_1_per_frame3=rad=0.08+0.035*min(bass,2);
wavecode_0_enabled=1
wavecode_0_samples=248
wavecode_0_bSpectrum=0
wavecode_0_bUseDots=0
wavecode_0_bDrawThick=1
wavecode_0_bAdditive=1
wavecode_0_scaling=1
wavecode_0_smoothing=0.4
wavecode_0_r=1
wavecode_0_g=1
wavecode_0_b=1
wavecode_0_a=1
wave_0_per_point1=t=sample*6.283185;
wave_0_per_point2=h=0.00000+0.28*sin(0.42*time);
wave_0_per_point3=u=3*t+0.21*time;
wave_0_per_point4=d=0.255+0.065*cos(5*t+h+time)+0.022*sin(29*t+0.7*time)+0.025*min(2,bass)*sin(7*t+h)+0.044*value1;
wave_0_per_point5=x=0.5+1.14*d*cos(u);
wave_0_per_point6=y=0.5+0.80*d*sin(u)+0.115*sin(2*t+h+time*0.45);
wave_0_per_point7=r=0.91+0.09*sin(5*t+time+h);
wave_0_per_point8=g=0.53+0.42*cos(5*t+time+h);
wave_0_per_point9=b=0.28+0.21*sin(5*t+time+h);
wave_0_per_point10=a=0.90;
wavecode_1_enabled=1
wavecode_1_samples=248
wavecode_1_bSpectrum=0
wavecode_1_bUseDots=0
wavecode_1_bDrawThick=1
wavecode_1_bAdditive=1
wavecode_1_scaling=1
wavecode_1_smoothing=0.4
wavecode_1_r=1
wavecode_1_g=1
wavecode_1_b=1
wavecode_1_a=1
wave_1_per_point1=t=sample*6.283185;
wave_1_per_point2=h=1.57080+0.28*sin(0.42*time);
wave_1_per_point3=u=3*t+0.21*time;
wave_1_per_point4=d=0.255+0.065*cos(5*t+h+time)+0.022*sin(29*t+0.7*time)+0.025*min(2,bass)*sin(7*t+h)+0.044*value1;
wave_1_per_point5=x=0.5+1.14*d*cos(u);
wave_1_per_point6=y=0.5+0.80*d*sin(u)+0.115*sin(2*t+h+time*0.45);
wave_1_per_point7=r=0.91+0.09*sin(5*t+time+h);
wave_1_per_point8=g=0.53+0.42*cos(5*t+time+h);
wave_1_per_point9=b=0.28+0.21*sin(5*t+time+h);
wave_1_per_point10=a=0.90;
wavecode_2_enabled=1
wavecode_2_samples=248
wavecode_2_bSpectrum=0
wavecode_2_bUseDots=0
wavecode_2_bDrawThick=1
wavecode_2_bAdditive=1
wavecode_2_scaling=1
wavecode_2_smoothing=0.4
wavecode_2_r=1
wavecode_2_g=1
wavecode_2_b=1
wavecode_2_a=1
wave_2_per_point1=t=sample*6.283185;
wave_2_per_point2=h=3.14159+0.28*sin(0.42*time);
wave_2_per_point3=u=3*t+0.21*time;
wave_2_per_point4=d=0.255+0.065*cos(5*t+h+time)+0.022*sin(29*t+0.7*time)+0.025*min(2,bass)*sin(7*t+h)+0.044*value1;
wave_2_per_point5=x=0.5+1.14*d*cos(u);
wave_2_per_point6=y=0.5+0.80*d*sin(u)+0.115*sin(2*t+h+time*0.45);
wave_2_per_point7=r=0.91+0.09*sin(5*t+time+h);
wave_2_per_point8=g=0.53+0.42*cos(5*t+time+h);
wave_2_per_point9=b=0.28+0.21*sin(5*t+time+h);
wave_2_per_point10=a=0.90;
wavecode_3_enabled=1
wavecode_3_samples=248
wavecode_3_bSpectrum=0
wavecode_3_bUseDots=0
wavecode_3_bDrawThick=1
wavecode_3_bAdditive=1
wavecode_3_scaling=1
wavecode_3_smoothing=0.4
wavecode_3_r=1
wavecode_3_g=1
wavecode_3_b=1
wavecode_3_a=1
wave_3_per_point1=t=sample*6.283185;
wave_3_per_point2=h=4.71239+0.28*sin(0.42*time);
wave_3_per_point3=u=3*t+0.21*time;
wave_3_per_point4=d=0.255+0.065*cos(5*t+h+time)+0.022*sin(29*t+0.7*time)+0.025*min(2,bass)*sin(7*t+h)+0.044*value1;
wave_3_per_point5=x=0.5+1.14*d*cos(u);
wave_3_per_point6=y=0.5+0.80*d*sin(u)+0.115*sin(2*t+h+time*0.45);
wave_3_per_point7=r=0.91+0.09*sin(5*t+time+h);
wave_3_per_point8=g=0.53+0.42*cos(5*t+time+h);
wave_3_per_point9=b=0.28+0.21*sin(5*t+time+h);
wave_3_per_point10=a=0.90;
)milk"},
    {"Glass", "Clear high notes for navigation and a bright confirmation", "omega-glass.txt",
     Kind::Sounds, MenuSounds::glass},
    {"Wood", "Short, lower taps with a mellow confirmation", "omega-wood.txt",
     Kind::Sounds, MenuSounds::wood},
};
} // namespace KODI::Xbox::Appearance
