#version 450

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_uv;
layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2D u_texture;

layout(set = 3, binding = 0) uniform WarpParams {
  float progress;   // 0 = normal, 1 = fully swallowed by the portal
  float center_x;   // portal position in uv (0..1)
  float center_y;
  float aspect;     // screen width / height
  float pad0;
  float pad1;
  float pad2;
  float pad3;
};

void main(){
  vec2 c = vec2(center_x, center_y);
  vec2 d = v_uv - c;
  d.x *= aspect;
  float r = length(d);

  float falloff = 1.0 - smoothstep(0.1, 0.35, r);
  float angle = progress * progress * 1.5 * falloff; //float is size of warp effect
  float s = sin(angle), co = cos(angle);
  vec2 rd = vec2(co * d.x - s * d.y, s * d.x + co * d.y);
  rd *= 1.0 + progress * 1.0 * falloff;
  rd.x /= aspect;

  vec2 uv = c + rd;
  vec3 col = texture(u_texture, clamp(uv, 0.0, 1.0)).rgb;

  // growing portal disc that swallows the screen
  float radius = progress * 0.12; //disc radius
  float edge = smoothstep(radius - 0.02, radius + 0.01, r); //edge radius
  float ring = smoothstep(radius - 0.04, radius - 0.02, r) * (1.0 - edge);
  vec3 portal_col = vec3(0.176, 0.922, 0.286); //inner disc color
  col = mix(portal_col, col, edge);
  col += ring * portal_col * 0.2;

  out_color = vec4(col, 1.0) * v_color;
}