
#include "raylib.h"
#include "staples.h"
#include "raymath.h"

#define BASE_WIDTH       640
#define BASE_HEIGHT      360
#define BORDER_THICKNESS 25.0f
#define ANIMATION_FPS    5.0f
#define CANVAS_SPLIT     ((R32)BASE_WIDTH * (1.0f/3.0f))

        R32 cursor_advance = 0;
        U32 glyph_index = 0;
        R64 start_cursor_time = 0.0f;
struct Window {
    S32 width;
    S32 height;
};

struct Canvas {
    RenderTexture2D render_tex;
    Rectangle       bounds;
};

struct Clickable {
    S32   width;
    S32   height;
    Color col;
    Color pressed_col;
    B32   is_hovered;
};

enum EntityType {
    EntityNone,
    EntityButton,
    EntityTalker,
};

struct Entity {
    Texture2D image;
    R32       scale;
    Vector2   position;

    U32       frame_count;
    R64       animation_start_time;

    Clickable  button;
    EntityType Type;
    B32        is_shaking;
};

enum Texture_Type {
    Texture_None,
    Texture_Com,
    Texture_Jar,
    Texture_Belt,

    Texture_Count,
};

struct Game_State {
    Window  window;
    Canvas  canvas;
    Vector2 mouse_pos;
    R64     world_time;
    U32     press_count;

    Texture2D texture[Texture_Count];

    Entity com;
    Entity jar;
    Entity clickable;
    Entity belt[2];
};


GLOBAL Game_State g_game_state;

INTERNAL Window SetWindowDimensions(S32 width, S32 height) {
    ASSERT(width > 0 && height > 0);
    Window result;
    result.width  = width;
    result.height = height;
    return result;
}

INTERNAL Rectangle AspectRatioFittedRectangle(S32 base_width, S32 base_height, 
                                              S32 window_width, S32 window_height) {
    Rectangle result {};

    if ((base_width    > 0) &&
        (base_height   > 0) &&
        (window_width  > 0) &&
        (window_height > 0)) {

        R32 optimal_width   = ((R32)window_height * ((R32)base_width  / (R32)base_height)); 
        R32 optimal_height  = ((R32)window_width  * ((R32)base_height / (R32)base_width));

        if (optimal_width > (R32)window_width) {
            result.width     = (R32)window_width;
            result.height    = optimal_height;
            R32 empty_height = (R32)window_height - optimal_height;
            result.x         = 0;
            result.y         = empty_height*0.5f;
        } else {
            result.width     = (R32)optimal_width;
            result.height    = (R32)window_height;
            R32 empty_width  = (R32)window_width - optimal_width;
            result.x         = empty_width*0.5f;
            result.y         = 0;
        }
    }

    return result;
}

INTERNAL void TextureLoad(Game_State *state) {
    state->texture[Texture_Com]  = LoadTexture("../assets/sprites/com.png");
    state->texture[Texture_Jar]  = LoadTexture("../assets/sprites/jar.png");
    state->texture[Texture_Belt] = LoadTexture("../assets/sprites/belt.png");

    for (U32 index = 1; index < Texture_Count; index++) {
        ASSERT(state->texture[index].id != 0);
        SetTextureFilter(state->texture[index], TEXTURE_FILTER_POINT);
    }
}

INTERNAL Entity EntityInit(Texture2D texture, R32 scale, Vector2 position, U32 frame_count = 1, R64 animation_start_time = 0.0f) {
    Entity result               = {};
    result.image                = texture;
    result.scale                = scale;
    result.position             = position;
    result.frame_count          = frame_count;
    result.animation_start_time = animation_start_time;
    return result;
}

INTERNAL void GameStateInit(Game_State *game_state) {
    // It's good to start the world time at a non-zero amount like
    // 100 so that initialisation on certain timers don't break. Most 
    // of the time timers are going to be less than the current world time, 
    // so this just stopped having to create a bunch of special cases to handle
    // the first frame.
    game_state->world_time = 100;

    // Window Init
    S32 window_width   = GetScreenWidth();
    S32 window_height  = GetScreenHeight();
    game_state->window = SetWindowDimensions(window_width, window_height); 

    // Canvas Init
    game_state->canvas.render_tex = LoadRenderTexture(BASE_WIDTH, BASE_HEIGHT);
    SetTextureFilter(game_state->canvas.render_tex.texture, TEXTURE_FILTER_POINT);
    game_state->canvas.bounds = AspectRatioFittedRectangle(BASE_WIDTH, BASE_HEIGHT,
                                                           window_width, window_height);

    TextureLoad(game_state);

    // Entity Init
    {
        R32 scale = 2.0f;
        Vector2 position = {0.5f*(CANVAS_SPLIT + BORDER_THICKNESS), 0.33333f*BASE_HEIGHT};
        U32 frame_count = 2;
        game_state->com = EntityInit(game_state->texture[Texture_Com], scale, position, frame_count);
    }

    R32 half_right_panel_width  = ((R32)BASE_WIDTH - (R32)CANVAS_SPLIT) * 0.5f;
    {
        R32 scale = 2.0f;
        Vector2 position = {CANVAS_SPLIT + half_right_panel_width, 0.5f*BASE_HEIGHT};
        game_state->jar = EntityInit(game_state->texture[Texture_Jar], scale, position);
    }

    {
        Texture2D texture   = game_state->texture[Texture_Belt];
        R32 scale = 7.0f;
        Vector2 position_0  = {CANVAS_SPLIT + half_right_panel_width*0.5f, 0.80f*BASE_HEIGHT};
        Vector2 position_1  = {position_0.x + texture.width * scale, position_0.y};
        game_state->belt[0] = EntityInit(texture, scale, position_0);
        game_state->belt[1] = EntityInit(texture, scale, position_1);
    }

    // Button Init
    {
        S32 width     = 64;
        S32 height    = 16;
        game_state->clickable.button.width       = width;
        game_state->clickable.button.height      = height;

        game_state->clickable.position           = {0.5f*(CANVAS_SPLIT + BORDER_THICKNESS), (BASE_HEIGHT * (2.0f/3.0f))};
        game_state->clickable.button.col         = GREEN;
        game_state->clickable.button.pressed_col = BLUE;
    }
}

INTERNAL void GameUpdate(Game_State *game_state, R32 delta_time) {
    game_state->world_time += (R64)delta_time;
    if (IsWindowResized()) {
        S32 width  = GetScreenWidth();
        S32 height = GetScreenHeight();
        if (width > 0 && height > 0){
            game_state->window        = SetWindowDimensions(width, height); 
            game_state->canvas.bounds = AspectRatioFittedRectangle(BASE_WIDTH, BASE_HEIGHT,
                                                                   game_state->window.width,
                                                                   game_state->window.height);
        }
    }

    // Translating mouse coordinates from screen space to game space
    Vector2 mouse_pos = GetMousePosition();
    Rectangle canvas = game_state->canvas.bounds;
    ASSERT(canvas.width > 0 && canvas.height > 0);
    mouse_pos.x = (mouse_pos.x - canvas.x) * ((R32)BASE_WIDTH  / (R32)canvas.width);
    mouse_pos.y = (mouse_pos.y - canvas.y) * ((R32)BASE_HEIGHT / (R32)canvas.height);
    game_state->mouse_pos = mouse_pos;

    // Button check
    R32 button_width   = (R32)game_state->clickable.button.width;
    R32 button_height  = (R32)game_state->clickable.button.height;
    Vector2 button_min = {game_state->clickable.position.x - (button_width*0.5f), game_state->clickable.position.y - (button_height*0.5f)};
    Vector2 button_max = {button_min.x + button_width, button_min.y + button_height};
    B32 hover_check    = (mouse_pos.x >= button_min.x && mouse_pos.x < button_max.x) &&
                         (mouse_pos.y >= button_min.y && mouse_pos.y < button_max.y);
    game_state->clickable.button.is_hovered = hover_check;

    Color button_col = BLUE;
    S32 mouse_left   = 0;
    B32 is_shaking   = false;
    if (hover_check && IsMouseButtonDown(mouse_left)) {
        button_col = RED;
        is_shaking = true;
    }
    game_state->jar.is_shaking               = is_shaking;
    game_state->clickable.button.pressed_col = button_col;

    S32 mouse_right = 1;
    if (IsMouseButtonPressed(mouse_right)) {
        if (game_state->press_count < 3) {
            game_state->press_count++;
        }
    }
}

INTERNAL void DrawCentredRect(Rectangle rect, Color col) {
    Vector2 position = {rect.x - rect.width*0.5f, rect.y - rect.height*0.5f};
    Vector2 size     = {rect.width, rect.height};
    DrawRectangleV(position, size, col);
}

INTERNAL void DrawCentredEntity(Entity *entity, Vector2 position, Color col, R64 world_time) {
    U32 frame_count = entity->frame_count;
    Vector2 texture_dimension = {(R32)entity->image.width, (R32)entity->image.height};

    ASSERT(frame_count);
    R32 frame_width = texture_dimension.x / frame_count;
    U32 current_frame = 0;
    if (frame_count > 1) {
        R64 elapsed_time = world_time - entity->animation_start_time;
        ASSERT(elapsed_time > 0.0f);
        current_frame = (U32)(elapsed_time * ANIMATION_FPS) % frame_count;
    }
    Rectangle source_rect = {frame_width*current_frame, 0, frame_width, texture_dimension.y};
    R32 scale             = entity->scale;
    ASSERT(scale > 0);
    Rectangle dest_rect   = {position.x, position.y, source_rect.width*scale, source_rect.height*scale};

    Vector2 origin        = {dest_rect.width*0.5f, dest_rect.height*0.5f};
    DrawTexturePro(entity->image, source_rect, dest_rect, origin, 0, col);
}

INTERNAL R32 AdvanceToNextGlyph(Font font, S32 codepoint, U32 font_size, R32 char_spacing) {
    U32 index = GetGlyphIndex(font, codepoint);
    R32 scale = (R32)font_size / font.baseSize;

    R32 result = 0;
    if (font.glyphs[index].advanceX == 0) {
        result = font.recs[index].width * scale;
    } else { 
        result = (R32)font.glyphs[index].advanceX * scale;
    }
    return result + char_spacing;
}

INTERNAL void DrawCursor(Vector2 position, R64 world_time, R64 start_time) {
}

INTERNAL void GameRender(Game_State *game_state) {
    // Draw to canvas
    BeginTextureMode(game_state->canvas.render_tex);
    ClearBackground(RAYWHITE);

    DrawCentredEntity(&game_state->com, game_state->com.position, WHITE, game_state->world_time);
    DrawCircleV(game_state->com.position, 2.0f, RED);

    Vector2 jar_draw_pos = game_state->jar.position;
    if (game_state->jar.is_shaking) {
        R32 t = (R32)game_state->world_time;
        R32 x_speed   = 73.0f;
        R32 y_speed   = 59.0f;
        R32 amplitude = 4.0f;

        jar_draw_pos.x += sinf(t*x_speed)*amplitude;
        jar_draw_pos.y += sinf(t*y_speed)*amplitude;
    }

    DrawCentredEntity(&game_state->jar, jar_draw_pos, WHITE, game_state->world_time);
    DrawCircleV(jar_draw_pos, 2.0f, RED);

    Vector2 button_draw_pos  = game_state->clickable.position;
    Rectangle button = {button_draw_pos.x, button_draw_pos.y,
                        (float)game_state->clickable.button.width, (float)game_state->clickable.button.height};
    Color col = game_state->clickable.button.is_hovered ? game_state->clickable.button.pressed_col : game_state->clickable.button.col;
    DrawCentredRect(button, col);
    DrawCircleV(button_draw_pos, 2.0f, RED);
    DrawCircleV(game_state->mouse_pos, 4.0f, RED);

    DrawCentredEntity(&game_state->belt[0], game_state->belt[0].position, WHITE, game_state->world_time);
    DrawCircleV(game_state->belt[0].position, 2.0f, RED);
    DrawCentredEntity(&game_state->belt[1], game_state->belt[1].position, WHITE, game_state->world_time);
    DrawCircleV(game_state->belt[1].position, 2.0f, RED);

    const char *text_array[] = {"I'm Com ",
                                "I'm a golden god when it comes to making jam",
                                "I'll show you!",
                                "Lets JAM!",};

    int array[5] = {0, 1, 2, 3, 4};

    // TODO: Make sure you get rid of this stupid shit eventually
    {
        U32 font_size = 12;
        Vector2 text_pos = {game_state->com.position.x - 0.5f*MeasureText(text_array[game_state->press_count], font_size), game_state->com.position.y - 7*font_size};
        DrawText(text_array[game_state->press_count], text_pos.x, text_pos.y, font_size, BLACK); 


        U32 array_count = sizeof(text_array[0]) / sizeof(text_array[0][0]);
        U32 next_index = (U32)(game_state->world_time * 2.0f) % array_count;
        if (glyph_index != next_index) {  
            R32 spacing = font_size / 10.0f;
            Font font = GetFontDefault();
            cursor_advance += AdvanceToNextGlyph(font, text_array[0][glyph_index], font_size, 1.0f);
            glyph_index = next_index;
        }

        if (next_index == 0) {
            cursor_advance = 0.0f;
        }

        DrawLineV(Vector2{text_pos.x + cursor_advance, text_pos.y}, Vector2{text_pos.x + cursor_advance, text_pos.y + 10.0f}, GREEN);
    }

    R32 a_third = 1.0f / 3.0f;
    Rectangle vertical_bar = {BASE_WIDTH*a_third, 0, BORDER_THICKNESS, BASE_HEIGHT};
    Rectangle border = {0, 0, BASE_WIDTH, BASE_HEIGHT};
    DrawRectangleLinesEx(vertical_bar, BORDER_THICKNESS, BROWN);
    DrawRectangleLinesEx(border, BORDER_THICKNESS, BROWN);

    EndTextureMode();

    // Draw texture/canvas to screen
    BeginDrawing();
    ClearBackground(BLACK);
    Rectangle source_rect = {0, 0, (R32)BASE_WIDTH, -(R32)BASE_HEIGHT};
    DrawTexturePro(game_state->canvas.render_tex.texture, source_rect, game_state->canvas.bounds, Vector2{0, 0}, 0, WHITE);

    EndDrawing();
}


int main() {
    B32 directory_changed = ChangeDirectory(GetApplicationDirectory());
    ASSERT(!directory_changed);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(BASE_WIDTH, BASE_HEIGHT, "Eternal Jam");
    SetTargetFPS(60);

    GameStateInit(&g_game_state);

    while(!WindowShouldClose()) {
        R32 delta_time = GetFrameTime();
        if (delta_time > 0.05f) {
            delta_time = 0.05f;
        }
        GameUpdate(&g_game_state, delta_time);
        GameRender(&g_game_state);
    }

    CloseWindow();
}
