
#include "raylib.h"
#include "staples.h"
#include "raymath.h"

#define BASE_WIDTH       640
#define BASE_HEIGHT      360
#define BORDER_THICKNESS 25.0f
#define CANVAS_SPLIT     (R32)BASE_WIDTH * (1.0f/3.0f)
#define FRAME_SPEED      (1.0f/60.0f) * 12

struct Window {
    S32  width;
    S32  height;
};

struct Canvas {
    RenderTexture2D render_tex;
    Rectangle bounds;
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
    Texture2D  image;
    Vector2    position;
    R32        scale;

    Rectangle  frame_rect;
    U32        frame_count;
    U32        current_frame;
    R32        last_frame_time;

    Clickable  button;
    EntityType Type;
    B32        is_shaking;
};

struct Game_State {
    Window  window;
    Canvas  canvas;
    Vector2 mouse_pos;
    R64     world_time;

    Entity  com;
    Entity  jar;
    Entity  clickable;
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

// TODO: Fix this up to make it not be so scuffed
INTERNAL Rectangle SetEntityFrameRect(Entity *entity, U32 current_frame) {
    ASSERT(entity->frame_count);
    S32 frame_width = entity->image.width / entity->frame_count;
    S32 frame_height = entity->image.height;
    Rectangle result = {(R32)current_frame*frame_width, 0.0f, (R32)frame_width, (R32)frame_height};
    return result;
}

INTERNAL void GameStateInit(Game_State *game_state) {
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

    // Entity Init
    U32 initial_frame           = 0; 
    game_state->com.image       = LoadTexture("../assets/sprites/com.png");
    game_state->com.scale       = 2.0f;
    game_state->com.position    = {0.5f*(CANVAS_SPLIT + BORDER_THICKNESS), 0.33333f*BASE_HEIGHT};
    game_state->com.frame_count = 2;
    game_state->com.current_frame = initial_frame;
    game_state->com.frame_rect    = SetEntityFrameRect(&game_state->com, initial_frame);

    game_state->jar.image       = LoadTexture("../assets/sprites/jar.png");
    game_state->jar.scale       = 2.0f;
    R32 half_right_panel_width  = ((R32)BASE_WIDTH - (R32)CANVAS_SPLIT) * 0.5f;
    game_state->jar.position    = {CANVAS_SPLIT + half_right_panel_width, 0.5f*BASE_HEIGHT};
    game_state->jar.frame_count = 1;
    game_state->jar.current_frame = initial_frame;
    game_state->jar.frame_rect    = SetEntityFrameRect(&game_state->jar, initial_frame);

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
}

INTERNAL void DrawCentredRect(Rectangle rect, Color col) {
    Vector2 position = {rect.x - rect.width*0.5f, rect.y - rect.height*0.5f};
    Vector2 size     = {rect.width, rect.height};
    DrawRectangleV(position, size, col);
}

INTERNAL void DrawCentredEntity(Entity *entity, Vector2 position, Color col) {
    Rectangle source_rect = entity->frame_rect;
    S32 scale             = entity->scale;
    ASSERT(scale);
    Rectangle dest_rect   = {position.x, position.y, source_rect.width*scale, source_rect.height*scale};

    Vector2 origin        = {source_rect.width*scale*0.5f, source_rect.height*scale*0.5f};
    DrawTexturePro(entity->image, source_rect, dest_rect, origin, 0, col);
}

INTERNAL void Animate(Entity *entity, R32 frame_speed, R32 world_time) {
    // TODO: Create this function
    if (entity->frame_count > 1) {
        if (entity->last_frame_time + frame_speed >= world_time) {
        return;
        } else {
            entity->last_frame_time = world_time;
            if (entity->current_frame < entity->frame_count - 1) {
                entity->current_frame++;
            } else {
                entity->current_frame = 0;
            }
            R32 frame_width = (R32)entity->image.width / (R32)entity->frame_count;
            entity->frame_rect.x = (R32)entity->current_frame*frame_width;
        }
    }
}

INTERNAL void GameRender(Game_State *game_state) {
    // Draw to canvas
    BeginTextureMode(game_state->canvas.render_tex);
    ClearBackground(RAYWHITE);

    R32 a_third = 1.0f / 3.0f;
    Rectangle vertical_bar = {BASE_WIDTH*a_third, 0, BORDER_THICKNESS, BASE_HEIGHT};
    Rectangle border = {0, 0, BASE_WIDTH, BASE_HEIGHT};
    DrawRectangleLinesEx(vertical_bar, BORDER_THICKNESS, BROWN);
    DrawRectangleLinesEx(border, BORDER_THICKNESS, BROWN);

    Animate(&game_state->com, FRAME_SPEED, game_state->world_time);
    DrawCentredEntity(&game_state->com, game_state->com.position, WHITE);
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

    DrawCentredEntity(&game_state->jar, jar_draw_pos, WHITE);
    DrawCircleV(jar_draw_pos, 2.0f, RED);

    Vector2 button_draw_pos  = game_state->clickable.position;
    Rectangle button = {button_draw_pos.x, button_draw_pos.y,
                        (float)game_state->clickable.button.width, (float)game_state->clickable.button.height};
    Color col = game_state->clickable.button.is_hovered ? game_state->clickable.button.pressed_col : game_state->clickable.button.col;
    DrawCentredRect(button, col);
    DrawCircleV(button_draw_pos, 2.0f, RED);
    DrawCircleV(game_state->mouse_pos, 4.0f, RED);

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
