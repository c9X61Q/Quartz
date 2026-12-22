#version 120
uniform sampler2D colortex0;

void main() {
    gl_FragColor=texture2D(colortex0,vec2(gl_TexCoord[0].x,1.0-gl_TexCoord[0].y));
}
