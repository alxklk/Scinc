// scgl_js.cpp - the OpenGL functions of scgl.h, compared as numbers: each
// check draws into a float framebuffer and prints the colour of a pixel, so
// the VM (scgl_dl.so on desktop GL) and the page (scgl_dl.js on WebGL 2)
// can be compared line by line. See scgl_js.md.
//
//   cd examples/claude/tests
//   Scinc scgl_js.cpp               # the VM (needs ../opengl/scgl_dl.so)
//   Scinc -js scgl_js.cpp           # scgl_js.cpp.html

#include <stdio.h>
#define SCGL_DL "../opengl/scgl_dl"
#include "../opengl/scgl.h"

float px[4];
float v4[4];
int fb;

// a 64x64 float target with an orthographic pixel projection
void Start(float r, float g, float b)
{
	glwBindFramebuffer(fb);
	glViewport(0, 0, 64, 64);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0.0, 64.0, 0.0, 64.0, -10.0, 10.0);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glClearColor(r, g, b, 1.0);
	glClear(GL_COLOR_BUFFER_BIT);
}

void Show(char* what, int x, int y)
{
	glwReadPixelsF(x, y, 1, 1, px);
	printf("%-30s %.3f %.3f %.3f %.3f\n", what, px[0], px[1], px[2], px[3]);
}

void Set4(float a, float b, float c, float d)
{
	v4[0] = a;
	v4[1] = b;
	v4[2] = c;
	v4[3] = d;
}

void Square(float x0, float y0, float x1, float y1)
{
	glBegin(GL_QUADS);
	glVertex2f(x0, y0);
	glVertex2f(x1, y0);
	glVertex2f(x1, y1);
	glVertex2f(x0, y1);
	glEnd();
}

// GL lights per vertex: a grid of 8x8 cells, as triangles (a quad's
// diagonal is the implementation's choice)
void Grid()
{
	glBegin(GL_TRIANGLES);
	for (int j = 0; j < 8; j++)
		for (int i = 0; i < 8; i++)
		{
			float x = i * 8.0;
			float y = j * 8.0;
			glVertex2f(x, y);
			glVertex2f(x + 8.0, y);
			glVertex2f(x + 8.0, y + 8.0);
			glVertex2f(x, y);
			glVertex2f(x + 8.0, y + 8.0);
			glVertex2f(x, y + 8.0);
		}
	glEnd();
}

char* vs =
	"#version 120\n"
	"varying vec2 p;\n"
	"void main()\n"
	"{\n"
	"	p = gl_Vertex.xy / 64;\n"
	"	gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
	"}\n";

// GLSL 1.20 that GLSL ES 3.00 rejects as it is: int literals as floats, an
// int index and loop, a uniform named 'texture'
char* fs =
	"#version 120\n"
	"varying vec2 p;\n"
	"uniform float k;\n"
	"uniform float texture;\n"
	"float w[3];\n"
	"void main()\n"
	"{\n"
	"	w[0] = 1; w[1] = 2; w[2] = 3;\n"
	"	float s = 0;\n"
	"	for (int i = 0; i < 3; i++) s += w[i];\n"
	"	gl_FragColor = vec4(pow(k, 2), s / 12, max(p.x, 0), texture * 2);\n"
	"}\n";

int main()
{
	if (!glwInit(200, 150, "scgl_js"))
	{
		printf("no OpenGL window\n");
		return 0;
	}
	int tex = glwFloatTexture(64, 64, GL_NEAREST);
	fb = glwTextureFramebuffer(tex);
	if (!fb)
	{
		printf("no float framebuffer\n");
		return 1;
	}

	Start(0.25, 0.5, 0.75);
	Show("clear", 10, 10);

	// flat shading takes the colour of one vertex: the last of a quad...
	Start(0.0, 0.0, 0.0);
	glShadeModel(GL_FLAT);
	glBegin(GL_QUADS);
	glColor3f(1.0, 0.0, 0.0); glVertex2f(0.0, 0.0);
	glColor3f(0.0, 1.0, 0.0); glVertex2f(64.0, 0.0);
	glColor3f(0.0, 0.0, 1.0); glVertex2f(64.0, 64.0);
	glColor3f(1.0, 1.0, 0.0); glVertex2f(0.0, 64.0);
	glEnd();
	Show("flat quad, near v0", 3, 3);
	Show("flat quad, near v2", 60, 60);
	// ...the first of a polygon, the fourth of a quad strip's quad
	Start(0.0, 0.0, 0.0);
	glBegin(GL_POLYGON);
	glColor3f(0.0, 1.0, 1.0); glVertex2f(0.0, 0.0);
	glColor3f(1.0, 0.0, 0.0); glVertex2f(64.0, 0.0);
	glColor3f(0.0, 1.0, 0.0); glVertex2f(64.0, 64.0);
	glColor3f(0.0, 0.0, 1.0); glVertex2f(0.0, 64.0);
	glEnd();
	Show("flat polygon", 32, 32);
	Start(0.0, 0.0, 0.0);
	glBegin(GL_QUAD_STRIP);
	glColor3f(1.0, 0.0, 0.0); glVertex2f(0.0, 0.0);
	glColor3f(0.0, 1.0, 0.0); glVertex2f(0.0, 64.0);
	glColor3f(0.0, 0.0, 1.0); glVertex2f(64.0, 0.0);
	glColor3f(1.0, 0.0, 1.0); glVertex2f(64.0, 64.0);
	glEnd();
	Show("flat quad strip", 32, 32);
	glShadeModel(GL_SMOOTH);

	// lighting: a directional light, the default ambient, a material
	Start(0.0, 0.0, 0.0);
	glEnable(GL_LIGHTING);
	glEnable(GL_LIGHT0);
	Set4(0.0, 0.6, 0.8, 0.0);
	glLightfv(GL_LIGHT0, GL_POSITION, v4);
	Set4(0.8, 0.4, 0.2, 1.0);
	glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, v4);
	Set4(0.5, 0.5, 0.5, 1.0);
	glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, v4);
	glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 10.0);
	glNormal3f(0.0, 0.0, 1.0);
	Square(0.0, 0.0, 64.0, 64.0);
	Show("directional light", 32, 32);
	// a point light with attenuation, and a spot light
	Start(0.0, 0.0, 0.0);
	Set4(32.0, 32.0, 20.0, 1.0);
	glLightfv(GL_LIGHT0, GL_POSITION, v4);
	glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION, 0.02);
	Grid();
	Show("point light, middle", 32, 32);
	Show("point light, corner", 2, 2);
	Start(0.0, 0.0, 0.0);
	glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION, 0.0);
	Set4(0.0, 0.0, -1.0, 0.0);
	glLightfv(GL_LIGHT0, GL_SPOT_DIRECTION, v4);
	glLightf(GL_LIGHT0, GL_SPOT_CUTOFF, 30.0);
	glLightf(GL_LIGHT0, GL_SPOT_EXPONENT, 2.0);
	Grid();
	Show("spot light, inside", 34, 30);
	Show("spot light, outside", 2, 2);
	glLightf(GL_LIGHT0, GL_SPOT_CUTOFF, 180.0);
	// the colour as the material
	Start(0.0, 0.0, 0.0);
	Set4(0.0, 0.0, 1.0, 0.0);
	glLightfv(GL_LIGHT0, GL_POSITION, v4);
	glEnable(GL_COLOR_MATERIAL);
	glColor3f(0.0, 1.0, 0.5);
	Square(0.0, 0.0, 64.0, 64.0);
	glDisable(GL_COLOR_MATERIAL);
	Show("colour material", 32, 32);
	// the back of a polygon with two-sided lighting
	Start(0.0, 0.0, 0.0);
	glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, 1);
	Set4(0.2, 0.2, 0.9, 1.0);
	glMaterialfv(GL_BACK, GL_DIFFUSE, v4);
	glNormal3f(0.0, 0.0, -1.0);
	Square(0.0, 64.0, 64.0, 0.0); // clockwise: its back is seen
	Show("two-sided, back", 32, 32);
	glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, 0);
	glDisable(GL_LIGHTING);

	// fog by the eye distance
	Start(0.0, 0.0, 0.0);
	glEnable(GL_FOG);
	glFogi(GL_FOG_MODE, GL_LINEAR);
	glFogf(GL_FOG_START, 0.0);
	glFogf(GL_FOG_END, 4.0);
	Set4(0.0, 0.0, 1.0, 1.0);
	glFogfv(GL_FOG_COLOR, v4);
	glColor3f(1.0, 1.0, 1.0);
	glBegin(GL_QUADS);
	glVertex3f(0.0, 0.0, -1.0);
	glVertex3f(64.0, 0.0, -1.0);
	glVertex3f(64.0, 64.0, -1.0);
	glVertex3f(0.0, 64.0, -1.0);
	glEnd();
	Show("linear fog", 32, 32);
	glFogi(GL_FOG_MODE, GL_EXP);
	glFogf(GL_FOG_DENSITY, 0.5);
	Square(0.0, 0.0, 64.0, 64.0);
	Show("exp fog at z=0", 32, 32);
	glDisable(GL_FOG);

	// a texture, modulated by the colour; replaced
	int pixels[4];
	pixels[0] = 0xFFFF0000;
	pixels[1] = 0xFF00FF00;
	pixels[2] = 0xFF0000FF;
	pixels[3] = 0x80FFFFFF;
	int t = glwGenTexture();
	glBindTexture(GL_TEXTURE_2D, t);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glwTexImage2D(2, 2, pixels);
	Start(0.0, 0.0, 0.0);
	glEnable(GL_TEXTURE_2D);
	glColor3f(0.5, 0.5, 0.5);
	glBegin(GL_QUADS);
	glTexCoord2f(0.0, 0.0); glVertex2f(0.0, 0.0);
	glTexCoord2f(1.0, 0.0); glVertex2f(64.0, 0.0);
	glTexCoord2f(1.0, 1.0); glVertex2f(64.0, 64.0);
	glTexCoord2f(0.0, 1.0); glVertex2f(0.0, 64.0);
	glEnd();
	Show("texture modulate, texel 0", 10, 10);
	Show("texture modulate, texel 3", 50, 50);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glBegin(GL_QUADS);
	glTexCoord2f(0.0, 0.0); glVertex2f(0.0, 0.0);
	glTexCoord2f(1.0, 0.0); glVertex2f(64.0, 0.0);
	glTexCoord2f(1.0, 1.0); glVertex2f(64.0, 64.0);
	glTexCoord2f(0.0, 1.0); glVertex2f(0.0, 64.0);
	glEnd();
	Show("texture replace, texel 1", 50, 10);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glDisable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, 0);

	// display lists: a colour the list does not set is the one current
	// when it runs; one it sets stays current after it
	int lists = glGenLists(2);
	glNewList(lists, GL_COMPILE);
	Square(0.0, 0.0, 32.0, 64.0);
	glEndList();
	glNewList(lists + 1, GL_COMPILE);
	glColor3f(0.0, 1.0, 1.0);
	glTranslatef(32.0, 0.0, 0.0);
	Square(0.0, 0.0, 32.0, 64.0);
	glEndList();
	Start(0.0, 0.0, 0.0);
	glColor3f(1.0, 0.0, 1.0);
	glCallList(lists);
	glCallList(lists + 1);
	Show("list, colour of the caller", 16, 32);
	Show("list, its own colour", 48, 32);
	glLoadIdentity();
	glBegin(GL_POINTS);
	glVertex2f(5.5, 5.5);
	glEnd();
	Show("colour after the list", 5, 5);

	// lines wider than a pixel
	Start(0.0, 0.0, 0.0);
	glColor3f(1.0, 1.0, 1.0);
	glLineWidth(5.0);
	glBegin(GL_LINES);
	glVertex2f(4.0, 30.5);
	glVertex2f(60.0, 30.5);
	glEnd();
	glLineWidth(1.0);
	Show("wide line, 2 px off", 32, 32);
	Show("wide line, 4 px off", 32, 34);

	// vertex arrays, quads by index
	float pos[8];
	pos[0] = 0.0; pos[1] = 0.0; pos[2] = 64.0; pos[3] = 0.0;
	pos[4] = 64.0; pos[5] = 64.0; pos[6] = 0.0; pos[7] = 64.0;
	float col[12];
	for (int i = 0; i < 12; i++)
		col[i] = 0.0;
	col[2] = 1.0; col[3] = 1.0; col[7] = 1.0; col[9] = 0.5; col[10] = 0.5; col[11] = 0.5;
	int idx[4];
	idx[0] = 0; idx[1] = 1; idx[2] = 2; idx[3] = 3;
	Start(0.0, 0.0, 0.0);
	glShadeModel(GL_FLAT);
	glwVertexArray(2, pos);
	glwColorArray(3, col);
	glDrawElements(GL_QUADS, 4, idx);
	glwDisableArrays();
	glShadeModel(GL_SMOOTH);
	Show("vertex arrays, flat quad", 32, 32);

	// a GLSL 1.20 shader
	int prog = glwCreateProgram(vs, fs);
	if (prog)
	{
		glUseProgram(prog);
		glUniform1f(glGetUniformLocation(prog, "k"), 0.5);
		glUniform1f(glGetUniformLocation(prog, "texture"), 0.25);
		Start(0.0, 0.0, 0.0);
		Square(0.0, 0.0, 64.0, 64.0);
		glUseProgram(0);
		Show("GLSL 1.20 shader", 32, 10);
	}
	else
		printf("GLSL 1.20 shader did not build\n");

	glwBindFramebuffer(0);
	printf("glGetError %d\n", glGetError());
	glwDone();
	return 0;
}
