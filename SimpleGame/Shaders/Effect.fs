#version 330

in vec2 v_TexCoord;
layout(location=0) out vec4 FragColor;

uniform float u_Time;
uniform int u_EffectType;
uniform float u_State;

float hash(vec2 position)
{
	return fract(sin(dot(position, vec2(127.1, 311.7))) * 43758.5453);
}

void main()
{
	vec2 uv = v_TexCoord;

	if (u_EffectType == 0)
	{
		float sway = sin(uv.y * 11.0 + u_Time * 5.0) * 0.08;
		sway += sin(uv.y * 23.0 - u_Time * 8.0) * 0.035;
		float flameWidth = mix(0.46, 0.03, uv.y);
		float shape = 1.0 - smoothstep(flameWidth - 0.08, flameWidth, abs(uv.x - 0.5 + sway));
		float breakup = 0.78 + hash(floor(uv * vec2(8.0, 15.0) + u_Time * 4.0)) * 0.22;
		float alpha = shape * smoothstep(0.0, 0.12, uv.y) * smoothstep(1.0, 0.55, uv.y) * breakup;
		vec3 fireColor = mix(vec3(1.0, 0.12, 0.02), vec3(1.0, 0.92, 0.30), uv.y);
		FragColor = vec4(fireColor, alpha);
	}
	else
	{
		vec2 centered = uv - vec2(0.5);
		float radius = length(centered);
		float lakeMask = 1.0 - smoothstep(0.477, 0.492, radius);
		float shallow = smoothstep(0.25, 0.49, radius);
		vec3 deep = mix(vec3(0.19, 0.28, 0.34), vec3(0.10, 0.40, 0.48), u_State);
		vec3 bank = mix(vec3(0.35, 0.43, 0.39), vec3(0.35, 0.65, 0.59), u_State);
		vec3 color = mix(deep, bank, shallow * 0.7);
		float waves = sin(uv.y * 170.0 + sin(uv.x * 21.0 + u_Time * 0.7) * 2.2 - u_Time * 2.1);
		float lengthMask = smoothstep(0.4, 0.9, sin(uv.x * 51.0 + uv.y * 37.0 + u_Time * 0.6));
		float crest = pow(max(0.0, waves), 15.0) * lengthMask;
		color += vec3(0.23, 0.30, 0.27) * crest * 0.62;
		float reflection = sin(uv.x * 24.0 + sin(uv.y * 11.0) + u_Time * 0.3);
		color += vec3(0.04, 0.07, 0.06) * reflection * (1.0 - shallow);
		float foam = smoothstep(0.466, 0.477, radius) * (1.0 - smoothstep(0.478, 0.488, radius));
		color = mix(color, vec3(0.69, 0.77, 0.64), foam * 0.47);
		FragColor = vec4(color, lakeMask);
	}
}
