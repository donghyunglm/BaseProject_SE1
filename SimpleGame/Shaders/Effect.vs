#version 330

in vec2 a_Position;
in vec2 a_TexCoord;
out vec2 v_TexCoord;

uniform vec2 u_Center;
uniform vec2 u_Size;

void main()
{
	v_TexCoord = a_TexCoord;
	gl_Position = vec4(a_Position * u_Size + u_Center, 0.0, 1.0);
}
