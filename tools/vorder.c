/* the order in which the GPU hands out the vertices of a primitive, and which side of a triangle is its front, for both provoking
 * vertex conventions of OpenGL. The last-vertex convention is OpenGL's order, the first-vertex one Direct3D's and Vulkan's. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <GL/gl.h>
#define F(ret, name, ...) typedef ret (APIENTRY *T##name)(__VA_ARGS__); static T##name name;
F(GLuint, glCreateShader, GLenum) F(void, glShaderSource, GLuint, GLsizei, const char *const *, const GLint *) F(void, glCompileShader, GLuint) F(void, glGetShaderiv, GLuint, GLenum, GLint *)
F(void, glGetShaderInfoLog, GLuint, GLsizei, GLsizei *, char *) F(GLuint, glCreateProgram, void) F(void, glAttachShader, GLuint, GLuint) F(void, glLinkProgram, GLuint) F(void, glGetProgramiv, GLuint, GLenum, GLint *)
F(void, glGetProgramInfoLog, GLuint, GLsizei, GLsizei *, char *) F(void, glUseProgram, GLuint) F(void, glTransformFeedbackVaryings, GLuint, GLsizei, const char *const *, GLenum) F(void, glGenBuffers, GLsizei, GLuint *)
F(void, glBindBuffer, GLenum, GLuint) F(void, glBufferData, GLenum, ptrdiff_t, const void *, GLenum) F(void, glBindBufferBase, GLenum, GLuint, GLuint) F(void, glBeginTransformFeedback, GLenum) F(void, glEndTransformFeedback, void)
F(void *, glMapBuffer, GLenum, GLenum) F(GLboolean, glUnmapBuffer, GLenum) F(void, glProvokingVertex, GLenum) F(void, glPatchParameteri, GLenum, GLint) F(void, glGenQueries, GLsizei, GLuint *)
F(void, glBeginQuery, GLenum, GLuint) F(void, glEndQuery, GLenum) F(void, glGetQueryObjectuiv, GLuint, GLenum, GLuint *)
#define GET(n) (n = (T##n)(void *)wglGetProcAddress(#n), n || (printf("no " #n "\n"), 0))
enum { VS = 0x8B31, FS = 0x8B30, GS = 0x8DD9, TCS = 0x8E88, TES = 0x8E87, XFB = 0x8C8E, FIRST = 0x8E4D, LAST = 0x8E4E };
#define HEAD "#version 400 compatibility\n"
static int Good, Bad; static GLuint Buffer, Query;

static GLuint Program(const char *Captured, int Count, ...)
{
    GLuint p = glCreateProgram(), s; GLint ok; char Log[600]; va_list a; int i;
    va_start(a, Count);
    for (i = 0; i < Count; ++i) { GLenum Type = va_arg(a, int); const char *Text = va_arg(a, const char *); s = glCreateShader(Type); glShaderSource(s, 1, &Text, NULL); glCompileShader(s); glGetShaderiv(s, 0x8B81, &ok); if (!ok) { glGetShaderInfoLog(s, sizeof(Log), NULL, Log); printf("shader %x: %s\n", Type, Log); ++Bad; } glAttachShader(p, s); }
    va_end(a);
    if (Captured) glTransformFeedbackVaryings(p, 1, &Captured, 0x8C8C);
    glLinkProgram(p); glGetProgramiv(p, 0x8B82, &ok); if (!ok) { glGetProgramInfoLog(p, sizeof(Log), NULL, Log); printf("program: %s\n", Log); ++Bad; }
    return p;
}
/* Captures the ids that come out of a draw and compares them */
static void Order(const char *Name, GLuint p, GLenum Draw, int Vertices, GLenum Captured, const int *Want, int Count)
{
    int i, Wrong = 0, *Got; GLuint Written = 0;
    glBindBufferBase(XFB, 0, Buffer); glBufferData(XFB, 4096, NULL, GL_DYNAMIC_DRAW); Got = glMapBuffer(XFB, GL_WRITE_ONLY); if (Got) memset(Got, 0xff, 4096); glUnmapBuffer(XFB);
    glUseProgram(p); glEnable(0x8C89); glBeginQuery(0x8C88, Query); glBeginTransformFeedback(Captured); glDrawArrays(Draw, 0, Vertices); glEndTransformFeedback(); glEndQuery(0x8C88); glDisable(0x8C89);
    glGetQueryObjectuiv(Query, 0x8866, &Written); Got = glMapBuffer(XFB, GL_READ_ONLY); if (!Got) { printf("  %s: no result\n", Name); ++Bad; return; }
    for (i = 0; i < Count; ++i) Wrong += Got[i] != Want[i];
    printf("  %-34s %s", Name, Wrong ? "WRONG" : "ok   "); for (i = 0; i < Count + 1 && i < 24; ++i) printf(i % 3 ? " %d" : " | %d", Got[i]); printf("  (%u primitives)\n", Written);
    if (Wrong) { printf("  %-34s wanted", ""); for (i = 0; i < Count; ++i) printf(i % 3 ? " %d" : " | %d", Want[i]); printf("\n"); ++Bad; } else ++Good;
    glUnmapBuffer(XFB);
}
/* A counterclockwise square has to be seen as front */
static void Side(const char *Name, GLuint p, GLenum Draw, int Vertices)
{
    static const GLenum Culled[] = { 0, GL_BACK, GL_FRONT }; static const unsigned Want[] = { 0xff, 0xff, 0 }; unsigned Seen[3]; int i, Wrong = 0;
    glUseProgram(p); glFrontFace(GL_CCW);
    for (i = 0; i < 3; ++i) { unsigned char c[4 * 4]; if (Culled[i]) { glEnable(GL_CULL_FACE); glCullFace(Culled[i]); } else glDisable(GL_CULL_FACE); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT); glDrawArrays(Draw, 0, Vertices); memset(c, 0x55, sizeof(c)); glReadPixels(20, 30, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c); glReadPixels(40, 34, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c + 4); Seen[i] = c[0] == c[4] ? c[0] : 0x100; Wrong += Seen[i] != Want[i]; if (!i && c[1] != 0xff) Wrong += 100; }
    printf("  %-34s %s seen %x, without back %x, without front %x%s\n", Name, Wrong ? "WRONG" : "ok   ", Seen[0], Seen[1], Seen[2], Wrong >= 100 ? ", the shader sees the back" : ""); if (Wrong) ++Bad; else ++Good; glDisable(GL_CULL_FACE);
}
/* Every triangle takes its colour from one vertex */
static void Flat(const char *Name, GLuint p, GLenum Draw, int Vertices, int Triangles, const int *Want)
{
    int i, Wrong = 0; unsigned char c[4]; printf("  %-34s", Name); glUseProgram(p); glClear(GL_COLOR_BUFFER_BIT); glDrawArrays(Draw, 0, Vertices);
    for (i = 0; i < Triangles; ++i) { glReadPixels(8 * i + 8, i % 2 ? 36 : 28, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, c); printf(" %d", c[2] / 10); Wrong += c[2] / 10 != Want[i]; } printf(Wrong ? " WRONG\n" : " ok\n"); if (Wrong) ++Bad; else ++Good;
}
int main(void)
{
    static const PIXELFORMATDESCRIPTOR d = { sizeof(d), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32, 0, 0, 0, 0, 0, 0, 8 }; HWND w; HDC dc; HGLRC c; int First;
    static const char Points[] = HEAD "flat out int id; flat out int v; void main() { id = v = gl_VertexID; gl_Position = vec4(gl_VertexID, 0, 0, 1); }";
    static const char Input[] = HEAD "layout(triangles) in; layout(points, max_vertices = 3) out; flat in int v[]; flat out int id; void main() { for (int i = 0; i < 3; ++i) { id = v[i]; gl_Position = vec4(0); EmitVertex(); EndPrimitive(); } }";
    static const char Strip[] = HEAD "layout(points) in; layout(triangle_strip, max_vertices = 6) out; flat out int id; void main() { for (int i = 0; i < 6; ++i) { id = i; gl_Position = vec4(0); EmitVertex(); } EndPrimitive(); }";
    static const char Corner[] = HEAD "out vec4 c; void main() { c = vec4(1); gl_Position = vec4(gl_VertexID % 2 == 1 ? 1 : -1, gl_VertexID / 2 % 2 == 1 ? 1 : -1, 0, 1); }";
    static const char List[] = HEAD "out vec4 c; const int n[6] = int[](0, 1, 2, 2, 1, 3); void main() { int i = n[gl_VertexID]; c = vec4(1); gl_Position = vec4(i % 2 == 1 ? 1 : -1, i / 2 == 1 ? 1 : -1, 0, 1); }";
    static const char Around[] = HEAD "out vec4 c; const vec2 n[4] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, 1)); void main() { c = vec4(1); gl_Position = vec4(n[gl_VertexID], 0, 1); }";
    static const char Same[] = HEAD "layout(triangles) in; layout(triangle_strip, max_vertices = 3) out; in vec4 c[]; out vec4 k; void main() { for (int i = 0; i < 3; ++i) { k = c[i]; gl_Position = gl_in[i].gl_Position; EmitVertex(); } EndPrimitive(); }";
    static const char Square[] = HEAD "layout(points) in; layout(triangle_strip, max_vertices = 4) out; out vec4 k; void main() { for (int i = 0; i < 4; ++i) { k = vec4(1); gl_Position = vec4(i % 2 == 1 ? 1 : -1, i / 2 == 1 ? 1 : -1, 0, 1); EmitVertex(); } EndPrimitive(); }";
    static const char Fragment[] = HEAD "out vec4 o; void main() { o = vec4(1, gl_FrontFacing ? 1 : 0, 0, 1); }";
    static const char Control3[] = HEAD "layout(vertices = 3) out; void main() { gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position; gl_TessLevelOuter[0] = gl_TessLevelOuter[1] = gl_TessLevelOuter[2] = 3; gl_TessLevelInner[0] = 3; }";
    static const char Control4[] = HEAD "layout(vertices = 4) out; void main() { gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position; gl_TessLevelOuter[0] = gl_TessLevelOuter[1] = gl_TessLevelOuter[2] = gl_TessLevelOuter[3] = 3; gl_TessLevelInner[0] = gl_TessLevelInner[1] = 3; }";
    static const char Eval3[] = HEAD "layout(triangles, ccw) in; void main() { gl_Position = gl_TessCoord.x * gl_in[0].gl_Position + gl_TessCoord.y * gl_in[1].gl_Position + gl_TessCoord.z * gl_in[2].gl_Position; }";
    static const char Eval4[] = HEAD "layout(quads, ccw) in; void main() { gl_Position = vec4(gl_TessCoord.xy * 2 - 1, 0, 1); }";
    static const char Eval4Cw[] = HEAD "layout(quads, cw) in; void main() { gl_Position = vec4(1 - gl_TessCoord.x * 2, gl_TessCoord.y * 2 - 1, 0, 1); }";
    static const char Zigzag[] = HEAD "flat out vec4 k; void main() { k = vec4(0, 0, gl_VertexID * 10 / 255.0 + 0.002, 1); gl_Position = vec4(gl_VertexID * 0.25 - 1, gl_VertexID % 2 == 1 ? 1 : -1, 0, 1); }";
    static const char FlatFragment[] = HEAD "flat in vec4 k; out vec4 o; void main() { o = k; }";
    GLuint pInput, pVertex, pStrip, pCorner, pList, pAround, pSame, pSquare, pTess3, pTess4, pTess4Cw, pTessSame, pZigzag, pListSame;
    static const int ListIds[] = { 0, 1, 2, 3, 4, 5 }, StripGl[] = { 0, 1, 2, 2, 1, 3, 2, 3, 4, 4, 3, 5, 4, 5, 6 }, StripD3d[] = { 0, 1, 2, 1, 3, 2, 2, 3, 4, 3, 5, 4, 4, 5, 6 };
    static const int FanGl[] = { 0, 1, 2, 0, 2, 3, 0, 3, 4 }, FanD3d[] = { 1, 2, 0, 2, 3, 0, 3, 4, 0 }, FlatGl[] = { 2, 3, 4, 5, 6 }, FlatD3d[] = { 0, 1, 2, 3, 4 };

    w = CreateWindowExA(0, "static", "vorder", WS_POPUP | WS_VISIBLE, 40, 300, 64, 64, NULL, NULL, NULL, NULL); dc = GetDC(w); SetPixelFormat(dc, ChoosePixelFormat(dc, &d), &d); c = wglCreateContext(dc); wglMakeCurrent(dc, c);
    printf("%s, %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    if (!(GET(glCreateShader) & GET(glShaderSource) & GET(glCompileShader) & GET(glGetShaderiv) & GET(glGetShaderInfoLog) & GET(glCreateProgram) & GET(glAttachShader) & GET(glLinkProgram) & GET(glGetProgramiv) & GET(glGetProgramInfoLog) & GET(glUseProgram) & GET(glTransformFeedbackVaryings)
        & GET(glGenBuffers) & GET(glBindBuffer) & GET(glBufferData) & GET(glBindBufferBase) & GET(glBeginTransformFeedback) & GET(glEndTransformFeedback) & GET(glMapBuffer) & GET(glUnmapBuffer) & GET(glProvokingVertex) & GET(glPatchParameteri) & GET(glGenQueries) & GET(glBeginQuery) & GET(glEndQuery) & GET(glGetQueryObjectuiv))) return 1;
    glGenBuffers(1, &Buffer); glGenQueries(1, &Query); glViewport(0, 0, 64, 64);
    pVertex = Program("id", 1, VS, Points); pInput = Program("id", 2, VS, Points, GS, Input); pStrip = Program("id", 2, VS, Points, GS, Strip);
    pCorner = Program(NULL, 2, VS, Corner, FS, Fragment); pList = Program(NULL, 2, VS, List, FS, Fragment); pAround = Program(NULL, 2, VS, Around, FS, Fragment); pSame = Program(NULL, 3, VS, Corner, GS, Same, FS, Fragment); pListSame = Program(NULL, 3, VS, List, GS, Same, FS, Fragment);
    pSquare = Program(NULL, 3, VS, Corner, GS, Square, FS, Fragment); pTess3 = Program(NULL, 4, VS, List, TCS, Control3, TES, Eval3, FS, Fragment); pTess4 = Program(NULL, 4, VS, Corner, TCS, Control4, TES, Eval4, FS, Fragment); pTess4Cw = Program(NULL, 4, VS, Corner, TCS, Control4, TES, Eval4Cw, FS, Fragment);
    { static const char SameTess[] = HEAD "layout(triangles) in; layout(triangle_strip, max_vertices = 3) out; void main() { for (int i = 0; i < 3; ++i) { gl_Position = gl_in[i].gl_Position; EmitVertex(); } EndPrimitive(); }"; pTessSame = Program(NULL, 5, VS, Corner, TCS, Control4, TES, Eval4, GS, SameTess, FS, Fragment); }
    pZigzag = Program(NULL, 2, VS, Zigzag, FS, FlatFragment);
    for (First = 0; First < 2; ++First)
    {
        printf("%s vertex provokes\n", First ? "first" : "last"); glProvokingVertex(First ? FIRST : LAST);
        Order("list, captured", pVertex, GL_TRIANGLES, 6, GL_TRIANGLES, ListIds, 6);
        Order("strip, captured", pVertex, GL_TRIANGLE_STRIP, 7, GL_TRIANGLES, First ? StripD3d : StripGl, 15);
        Order("strip, seen by the geometry shader", pInput, GL_TRIANGLE_STRIP, 7, GL_POINTS, First ? StripD3d : StripGl, 15);
        Order("fan, captured", pVertex, GL_TRIANGLE_FAN, 5, GL_TRIANGLES, First ? FanD3d : FanGl, 9);
        Order("fan, seen by the geometry shader", pInput, GL_TRIANGLE_FAN, 5, GL_POINTS, First ? FanD3d : FanGl, 9);
        Order("strip from the geometry shader", pStrip, GL_POINTS, 1, GL_TRIANGLES, First ? StripD3d : StripGl, 12);
        Flat("flat colour of a strip", pZigzag, GL_TRIANGLE_STRIP, 7, 5, First ? FlatD3d : FlatGl);
        Side("list", pList, GL_TRIANGLES, 6); Side("strip", pCorner, GL_TRIANGLE_STRIP, 4); Side("fan", pAround, GL_TRIANGLE_FAN, 4);
        Side("list through geometry shader", pListSame, GL_TRIANGLES, 6); Side("strip through geometry shader", pSame, GL_TRIANGLE_STRIP, 4); Side("strip from the geometry shader", pSquare, GL_POINTS, 1);
        glPatchParameteri(0x8E72, 3); Side("triangle patches", pTess3, 0xE, 6); glPatchParameteri(0x8E72, 4); Side("square patch", pTess4, 0xE, 4); Side("square patch, clockwise", pTess4Cw, 0xE, 4); Side("patch through geometry shader", pTessSame, 0xE, 4);
    }
    printf("vorder: %d checks passed, %d failed, GL error %x\n", Good, Bad, glGetError()); fflush(NULL); wglMakeCurrent(NULL, NULL); return Bad != 0;
}
