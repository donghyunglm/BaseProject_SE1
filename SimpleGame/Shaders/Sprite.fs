#version 330
in vec2 v_TexCoord;
out vec4 FragColor;
uniform sampler2D u_Atlas;
uniform float u_Alpha;
uniform float u_Flash;
void main()
{
	vec4 ink = texture(u_Atlas, v_TexCoord);
	if (ink.a < 0.04) discard;
	FragColor = vec4(mix(ink.rgb, vec3(1.0, 0.91, 0.73), u_Flash), ink.a * u_Alpha);
}
