#ifndef GL_SHADER_H
#define GL_SHADER_H

/* A shader compiled and a program linked, the steps every pass of the
 * remastered picture takes (src/port/gl/). Each file of it has OpenGL's
 * functions as pointers of its own, loaded by its start; this header is
 * included after them and calls them by name, so it is the file's own
 * glCreateShader and the rest that run. Where a step fails, its log is
 * written into `log` (`room` bytes), and the file says it its own way. */

/* `text` compiled as a shader of `kind`: the shader, or 0. */
static inline GLuint port_GlShaderMake(
    GLenum kind, const char *text, char *log, GLsizei room) {
    GLuint shader = glCreateShader(kind);
    GLint ok = GL_FALSE;

    glShaderSource(shader, 1, &text, NULL);
    glCompileShader(shader);
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        log[0] = 0;
        glGetShaderInfoLog(shader, room, NULL, log);
        return 0;
    }
    return shader;
}

/* The `count` shaders linked into a program: the program, or 0. A shader
 * of 0 is one that did not compile, and nothing is linked. */
static inline GLuint port_GlShaderLink(
    const GLuint *shaders, s32 count, char *log, GLsizei room) {
    GLuint program;
    GLint ok = GL_FALSE;
    s32 i;

    log[0] = 0;
    for (i = 0; i < count; i++) {
        if (shaders[i] == 0) {
            return 0;
        }
    }
    program = glCreateProgram();
    for (i = 0; i < count; i++) {
        glAttachShader(program, shaders[i]);
    }
    glLinkProgram(program);
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        glGetProgramInfoLog(program, room, NULL, log);
        return 0;
    }
    return program;
}

#endif /* GL_SHADER_H */
