// drawings.cpp - JVG test: each SVG of graphic/SVG once, still and animated
//
//   cd examples/claude/JVG_Test_Suite/drawings && Scinc drawings.cpp
//   Scinc -js drawings.cpp     (then open drawings.cpp.html)
//
// Top row: the heart as drawn, the heart at t=1.3 of its animation (a hue
// track turns it green), the spaceship. Bottom row: satellite, dog, the man
// (Hips.svg) still and at t=1.7 of his walk. The page should look like the
// VM's window: gradient fills and the colour track are the things to check.
#include "graphics.h"
#include "svg.h"
#include "../../../ws.h"
Graph g;
int main()
{
	int ssat=SVGLoad("satellite.svg");
	int sship=SVGLoad("spaceship.svg");
	int dog=SVGLoad("dog.svg");
	int heart=SVGLoad("Heart0.svg","Heart0.cen");
	int heartAnim=SVGLoadAnimation(heart,"Heart0.ami");
	int hips=SVGLoad("Hips.svg","Hips.cen");
	int hipsAnim=SVGLoadAnimation(hips,"Hips.ami");
	while(true)
	{
		g.rgb(.3,.1,.0);
		g.FillRT();
		SVGSetTransform(10,10,.4,0,0,.4); SVGDraw(heart);
		SVGSetTransform(220,10,.4,0,0,.4); SVGDrawAnimated(heart,heartAnim,1.3);
		SVGSetTransform(420,10,.4,0,0,.4); SVGDraw(sship);
		SVGSetTransform(10,240,.5,0,0,.5); SVGDraw(ssat);
		SVGSetTransform(220,240,1,0,0,1); SVGDraw(dog);
		SVGSetTransform(420,240,4,0,0,4); SVGDraw(hips);
		SVGSetTransform(520,240,4,0,0,4); SVGDrawAnimated(hips,hipsAnim,1.7);
		Present();
	}
	return 0;
}
