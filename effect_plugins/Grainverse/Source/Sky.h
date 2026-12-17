#pragma once
#include "Processor.h"

namespace gv
{
// These two textures are cached for all open editors. The audio thread never renders.
struct Sky
{
    juce::Image sea {juce::Image::RGB, 1000, 340, false};
    juce::Image lens {juce::Image::ARGB, 720, 340, true};

    static float hash(int x, int y)
    {
        uint32_t n = x*0x1f123bb5u + y*0x5f356495u;
        n = (n ^ (n >> 16)) * 0x7feb352du;
        n = (n ^ (n >> 15)) * 0x846ca68bu;
        return (n ^ (n >> 16)) / 4294967296.f;
    }

    static float noise(float x, float y)
    {
        int i = (int) std::floor(x), j = (int) std::floor(y);
        float a = x-i, b = y-j;
        a *= a*(3-2*a);
        b *= b*(3-2*b);
        return (1-b)*((1-a)*hash(i,j)+a*hash(i+1,j)) + b*((1-a)*hash(i,j+1)+a*hash(i+1,j+1));
    }

    static float cloud(float x, float y)
    {
        float n = 0, w = .54f;
        for (int k = 0; k < 7; ++k)
        {
            n += w*(noise(x,y)-.5f);
            float q = x;
            x = x*1.73f + y*1.12f;
            y = y*1.73f - q*1.12f;
            w *= .53f;
        }
        return n;
    }

    static float bell(float x) { return std::exp(-x*x); }
    static juce::uint8 byte(float x) { return (juce::uint8) (255 * limit(x)); }

    Sky()
    {
        using namespace juce;
        {
            Image::BitmapData pixels(sea, Image::BitmapData::writeOnly);
            for (int y = 0; y < sea.getHeight(); ++y)
                for (int x = 0; x < sea.getWidth(); ++x)
                {
                    float u = (x-500)*.002f, v = (y-170)*.006f;
                    float a = cloud(3*u, 2*v+8), b = cloud(5*u+a, 4*v+2*a);
                    float q = v + .43f*std::sin(u*3.9f) - .28f*u + a + .35f*b;
                    float filaments = cloud(6*u + 2*b, 6*q + 3*a);
                    float mist = (.6f+1.8f*b) * bell(q*1.9f) + .25f * bell(q*.85f);
                    float rib = 1-std::abs(4*filaments);
                    float bright = jmax(0.f, mist) * (.39f + .9f*filaments + .24f*rib);
                    bright *= (.48f+.67f*std::abs(u)) * (1-.48f*v*v);
                    float blue = limit(.5f - 1.8f*u + .6f*v + 2*a);
                    float dust = hash(x,y)*.024f;
                    float haze = .09f*bell((v-.5f)*2) * (.8f+a);
                    pixels.setPixelColour(x, y, Colour(byte(.013f + dust + bright*(.12f+.62f*(1-blue))),
                        byte(.036f + dust + haze + bright*(.28f+.85f*blue)),
                        byte(.095f + dust + haze*1.3f + bright*1.36f)));
                }
        }
        Graphics stars(sea);
        Random rng(4758);
        for (int i = 0; i < 3050; ++i)
        {
            float x = rng.nextFloat()*1000, y = rng.nextFloat()*340;
            float r = .2f + 1.8f*std::pow(rng.nextFloat(), 6.f);
            auto colour = Colour(0xff9efffb).interpolatedWith(Colour(0xffffceff), rng.nextFloat());
            if (i % 117 == 0)
            {
                stars.setGradientFill(ColourGradient(colour.withAlpha(.26f),x,y,colour.withAlpha(0.f),x+8,y,true));
                stars.fillEllipse(x-8,y-8,16,16);
                stars.setColour(colour.withAlpha(.5f));
                stars.drawLine(x-4,y,x+4,y,.65f);
                stars.drawLine(x,y-5,x,y+5,.65f);
            }
            stars.setColour(colour.withAlpha(.2f + .8f*rng.nextFloat()));
            stars.fillEllipse(x,y,r,r);
        }

        // Tilted accretion disc and the two lensed images of its rear edge.
        Image::BitmapData pixels(lens, Image::BitmapData::writeOnly);
        for (int j = 0; j < lens.getHeight(); ++j)
            for (int i = 0; i < lens.getWidth(); ++i)
            {
                float u = (i-360)/60.f, v = (j-170)/60.f;
                float x = .987f*u - .16f*v, y = .16f*u + .987f*v;
                float radius = std::sqrt(x*x+y*y), d = radius-1;
                float angle = std::atan2(y,x);
                float turbulence = cloud(4*x, 9*y);
                float col = limit(.52f + .42f*x + .18f*turbulence);
                float halo = .35f*bell(d*2.2f) + .18f*bell(d*.94f);
                float light = 1.34f*bell(d*53) + .27f*bell(d*13) + halo;
                float arc = std::sqrt(x*x+(y<0 ? .77f : .91f)*y*y);
                float f = noise(arc*94, angle*3) + .5f*noise(arc*51,angle*9);
                light += (.12f+.61f*f)*bell((arc-1.045f)*11);
                if (d<0) light *= bell(d*29);
                float bend = .27f*bell(x*.86f);
                float z = y-bend;
                float rr = std::sqrt(x*x + 24*z*z);
                float disc = .13f*bell(z*3) + .37f*bell(z*12) + .61f*bell(z*43);
                float trails = (.16f+.84f*noise(rr*13, x*2))*(.5f+.9f*noise(rr*6,x*3+2));
                disc += (.18f+.69f*trails)*bell((rr-2.45f)*.85f)*(z>0 ? .82f : .24f);
                disc *= .34f + .66f*limit(radius*1.5f-.38f);
                disc *= bell(x*.39f) * (1.1f+.48f*turbulence);
                light = (light + disc) * limit(2.82f-std::abs(v)) * limit(6-std::abs(u));
                float alpha = jmax(limit(-d*48), limit(1.7f*light));
                if (alpha < .004f) continue;
                float white = light*light*.29f;
                pixels.setPixelColour(i,j,Colour(byte((light*(.12f+.62f*col)+white)/alpha),
                    byte((light*(.96f-.52f*col)+white)/alpha),
                    byte((light*1.36f+white)/alpha+.018f),byte(alpha)));
            }
    }
};
}
