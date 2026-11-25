#version 330
in vec2 v_TexCoord;
out vec4 FragColor;
uniform sampler2D u_Atlas;
uniform float u_Alpha;
uniform float u_Flash;
uniform bool u_Monochrome;
uniform vec3 u_Color;
void main()
{
	vec4 ink = texture(u_Atlas, v_TexCoord);
	if (u_Monochrome) ink = vec4(u_Color, ink.r);
	if (ink.a < 0.04) discard;
	FragColor = vec4(mix(ink.rgb, vec3(1.0, 0.91, 0.73), u_Flash), ink.a * u_Alpha);
}
