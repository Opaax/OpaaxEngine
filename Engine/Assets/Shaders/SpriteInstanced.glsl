#type vertex
#version 450 core

// The vertex stage of instanced quads (particles), used with the fragment stage of Sprite.glsl or of a
// game's sprite shader: its outputs are theirs. The first attributes are Sprite.glsl's, given once for the
// draw by its four corners; the last ones are each instance's (Renderer/QuadInstance.h).
layout(location = 0) in vec3  a_Position;     // the corner of a quad of size 1
layout(location = 1) in vec4  a_Color;
layout(location = 2) in vec2  a_TexCoord;     // 0..1 across the quad
layout(location = 3) in float a_TexIndex;
layout(location = 4) in vec2  a_InnerHalf;
layout(location = 5) in vec2  a_MaskUV;       // x: the seconds to draw before the instances' step
layout(location = 6) in float a_MaskIndex;
layout(location = 7) in float a_NormalIndex;
layout(location = 8) in vec4  a_Emissive;
layout(location = 9) in vec2  a_RotationCS;
layout(location = 10) in vec4 a_UVFrame;

layout(location = 11) in vec4 i_Place;        // xy: position, z: size, w: rotation
layout(location = 12) in vec3 i_Motion;       // xy: velocity, z: spin, a second
layout(location = 13) in vec4 i_Color;
layout(location = 14) in vec4 i_UV;           // min uv, max uv

layout(std140, binding = 1) uniform CameraUBO
{
    mat4 u_ViewProjection;
    vec4 u_PassParams;
};

layout(location = 0) out vec4  v_Color;
layout(location = 1) out vec2  v_TexCoord;
layout(location = 2) out float v_TexIndex;
layout(location = 3) out vec2  v_InnerHalf;
layout(location = 4) out vec2  v_MaskUV;
layout(location = 5) out float v_MaskIndex;
layout(location = 6) out float v_NormalIndex;
layout(location = 7) out vec4  v_Emissive;
layout(location = 8) out vec2  v_RotationCS;
layout(location = 9) out vec2  v_WorldPosition;
layout(location = 10) flat out vec4 v_UVFrame;

void main()
{
    // Between two steps, back along the way it came.
    vec2  lCentre = i_Place.xy - i_Motion.xy * a_MaskUV.x;
    float lAngle  = i_Place.w - i_Motion.z * a_MaskUV.x;
    vec2  lTurn   = vec2(cos(lAngle), sin(lAngle));
    vec2  lCorner = a_Position.xy * i_Place.z;
    vec2  lWorld  = lCentre + vec2(lTurn.x * lCorner.x - lTurn.y * lCorner.y,
                                   lTurn.y * lCorner.x + lTurn.x * lCorner.y);

    gl_Position     = u_ViewProjection * vec4(lWorld, 0.0, 1.0);
    v_Color         = a_Color * i_Color;
    v_TexCoord      = mix(i_UV.xy, i_UV.zw, a_TexCoord);
    v_TexIndex      = a_TexIndex;
    v_InnerHalf     = a_InnerHalf;
    v_MaskUV        = vec2(0.0);
    v_MaskIndex     = a_MaskIndex;
    v_NormalIndex   = a_NormalIndex;
    v_Emissive      = a_Emissive;
    v_RotationCS    = lTurn;
    v_WorldPosition = lWorld;
    v_UVFrame       = vec4(min(i_UV.xy, i_UV.zw), max(i_UV.xy, i_UV.zw));
}
