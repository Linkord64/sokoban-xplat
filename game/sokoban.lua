-- Порт ретро-игры Sokoban (Hiroyuki Imabayashi, Thinking Rabbit, 1982).
-- Платформо-независимая игровая логика на Lua 5.4.
-- Вызывается ядром: init(), update(key), draw().
-- API ядра: cls([bg]), text(x, y, str [, fg [, bg]]),
--           fill(x, y, w, h [, fg [, bg [, ch]]]), quit().

local BLACK, BLUE, GREEN, CYAN, RED = 0, 1, 2, 3, 4
local MAGENTA, BROWN, LGRAY, DGRAY = 5, 6, 7, 8
local LBLUE, LGREEN, LCYAN, LRED = 9, 10, 11, 12
local LMAGENTA, YELLOW, WHITE = 13, 14, 15

local VIEW_X, VIEW_Y = 2, 1
local VIEW_W, VIEW_H = 52, 23
local PANEL_X = 58

-- Направления движения
DIRS = {
  up    = { x = 0,  y = -1 },
  down  = { x = 0,  y = 1 },
  left  = { x = -1, y = 0 },
  right = { x = 1,  y = 0 },
}

-- Классические уровни в стандартном формате Sokoban:
-- '#' стена, ' ' пол, '.' цель, '$' ящик, '*' ящик на цели,
-- '@' кладовщик, '+' кладовщик на цели.
LEVELS = {
  {
    name = "Warehouse 1",
    rows = {
      "#########",
      "#   .   #",
      "#   $   #",
      "#. $@$ .#",
      "#       #",
      "#########",
    },
  },
  {
    name = "Corridor",
    rows = {
      "##########",
      "#  #     #",
      "#  $  .  #",
      "# @$ #   #",
      "#  $  .  #",
      "#  #  .  #",
      "##########",
    },
  },
  {
    name = "Pillars",
    rows = {
      "###########",
      "#         #",
      "# . # # . #",
      "# $$ @ $$ #",
      "#    .    #",
      "#    .    #",
      "###########",
    },
  },
  {
    name = "Storage",
    rows = {
      "##########",
      "#  .  .  #",
      "#  $##$  #",
      "#  *  $  #",
      "#  #  .  #",
      "#  @     #",
      "##########",
    },
  },
  {
    name = "Grand Hall",
    rows = {
      "###########",
      "#   . .   #",
      "#  $$ $$  #",
      "#  # . #  #",
      "#   . .   #",
      "#    $    #",
      "#    @    #",
      "###########",
    },
  },
}

local HELP_LINES = {
  "        SOKOBAN (1982) - HELP        ",
  "                                     ",
  " Push every box [] onto a goal ..    ",
  " You can push only one box at a time ",
  " and you cannot pull boxes.          ",
  "                                     ",
  " Arrows / WASD : Move / Push         ",
  " U / Z         : Undo last move      ",
  " R             : Restart level       ",
  " N / P         : Next / Prev level   ",
  " Esc / Q       : Quit game           ",
  "                                     ",
  "      Press any key to continue      ",
}

-- Всё состояние игры хранится в одной глобальной таблице G.
-- Состояния (G.state): intro, help, play, clear, win.
G = {
  state = "intro",
  prev_state = "intro",
  level = 1,
  w = 0,
  h = 0,
  walls = {},
  goals = {},
  boxes = {},
  goal_count = 0,
  box_count = 0,
  px = 0,
  py = 0,
  moves = 0,
  pushes = 0,
  history = {},
  best = {},
}

function cell_key(x, y)
  return y * G.w + x
end

local function in_bounds(x, y)
  return x >= 0 and x < G.w and y >= 0 and y < G.h
end

function count_placed()
  local n = 0
  for k in pairs(G.boxes) do
    if G.goals[k] then n = n + 1 end
  end
  return n
end

function is_level_cleared()
  return G.goal_count > 0 and count_placed() == G.goal_count
end

function load_level(idx)
  if idx < 1 then idx = 1 end
  if idx > #LEVELS then idx = #LEVELS end
  local lvl = LEVELS[idx]
  local max_w = 0
  for _, row in ipairs(lvl.rows) do
    if #row > max_w then max_w = #row end
  end

  G.level = idx
  G.w = max_w
  G.h = #lvl.rows
  G.walls = {}
  G.goals = {}
  G.boxes = {}
  G.goal_count = 0
  G.box_count = 0
  G.px = 0
  G.py = 0
  G.moves = 0
  G.pushes = 0
  G.history = {}
  G.state = "play"

  for y = 0, G.h - 1 do
    local row = lvl.rows[y + 1]
    for x = 0, G.w - 1 do
      local ch = x < #row and row:sub(x + 1, x + 1) or " "
      local k = cell_key(x, y)
      if ch == "#" then
        G.walls[k] = true
      elseif ch == "." then
        G.goals[k] = true
        G.goal_count = G.goal_count + 1
      elseif ch == "$" then
        G.boxes[k] = true
        G.box_count = G.box_count + 1
      elseif ch == "*" then
        G.goals[k] = true
        G.boxes[k] = true
        G.goal_count = G.goal_count + 1
        G.box_count = G.box_count + 1
      elseif ch == "@" then
        G.px, G.py = x, y
      elseif ch == "+" then
        G.goals[k] = true
        G.goal_count = G.goal_count + 1
        G.px, G.py = x, y
      end
    end
  end
end

function move_player(dir)
  if G.state ~= "play" then return false end
  local d = DIRS[dir]
  if not d then return false end

  local nx, ny = G.px + d.x, G.py + d.y
  if not in_bounds(nx, ny) then return false end
  local nk = cell_key(nx, ny)
  if G.walls[nk] then return false end

  local entry = { px = G.px, py = G.py, pushed = false }
  if G.boxes[nk] then
    local bx, by = nx + d.x, ny + d.y
    if not in_bounds(bx, by) then return false end
    local bk = cell_key(bx, by)
    if G.walls[bk] or G.boxes[bk] then return false end

    G.boxes[nk] = nil
    G.boxes[bk] = true
    G.pushes = G.pushes + 1
    entry.pushed = true
    entry.bx, entry.by = nx, ny
    entry.nbx, entry.nby = bx, by
  end

  G.history[#G.history + 1] = entry
  G.px, G.py = nx, ny
  G.moves = G.moves + 1

  if is_level_cleared() then
    local prev_best = G.best[G.level]
    if not prev_best or G.moves < prev_best then
      G.best[G.level] = G.moves
    end
    G.state = G.level < #LEVELS and "clear" or "win"
  end
  return true
end

function undo_move()
  if G.state ~= "play" or #G.history == 0 then return false end
  local entry = table.remove(G.history)
  G.px, G.py = entry.px, entry.py
  G.moves = G.moves - 1
  if entry.pushed then
    G.boxes[cell_key(entry.nbx, entry.nby)] = nil
    G.boxes[cell_key(entry.bx, entry.by)] = true
    G.pushes = G.pushes - 1
  end
  return true
end

-- ---------- Функции, вызываемые ядром ----------

function init()
  load_level(1)
  G.state = "intro"
  G.prev_state = "intro"
end

function update(key)
  if not key then return end

  if G.state == "intro" then
    if key == "enter" then
      load_level(1)
    elseif key == "help" then
      G.prev_state = "intro"
      G.state = "help"
    end
    return
  elseif G.state == "help" then
    G.state = G.prev_state
    return
  elseif G.state == "clear" then
    if key == "enter" or key == "next" then
      load_level(G.level + 1)
    elseif key == "restart" then
      load_level(G.level)
    end
    return
  elseif G.state == "win" then
    if key == "enter" or key == "restart" then
      load_level(1)
    end
    return
  end

  if DIRS[key] then
    move_player(key)
  elseif key == "undo" then
    undo_move()
  elseif key == "restart" then
    load_level(G.level)
  elseif key == "next" then
    load_level(G.level < #LEVELS and G.level + 1 or 1)
  elseif key == "prev" then
    load_level(G.level > 1 and G.level - 1 or #LEVELS)
  elseif key == "help" then
    G.prev_state = "play"
    G.state = "help"
  end
end

-- ---------- Отрисовка в буфер 80x25 ----------

local function center_in_view(y, str, fg, bg)
  local x = VIEW_X + (VIEW_W - #str) // 2
  text(x, y, str, fg, bg)
end

local function draw_board()
  local ox = VIEW_X + (VIEW_W - G.w * 2) // 2
  local oy = VIEW_Y + (VIEW_H - G.h) // 2

  for y = 0, G.h - 1 do
    for x = 0, G.w - 1 do
      local k = cell_key(x, y)
      local sx, sy = ox + x * 2, oy + y
      if G.walls[k] then
        text(sx, sy, "##", LGRAY, DGRAY)
      elseif G.px == x and G.py == y then
        if G.goals[k] then
          text(sx, sy, "@@", YELLOW, BLUE)
        else
          text(sx, sy, "@@", WHITE, LBLUE)
        end
      elseif G.boxes[k] then
        if G.goals[k] then
          text(sx, sy, "[]", WHITE, GREEN)
        else
          text(sx, sy, "[]", YELLOW, BROWN)
        end
      elseif G.goals[k] then
        text(sx, sy, "..", LCYAN, BLACK)
      else
        text(sx, sy, "  ", BLACK, BLACK)
      end
    end
  end
end

local function draw_sidebar()
  local placed = count_placed()
  local best = G.best[G.level]

  text(PANEL_X, 1, "S O K O B A N", YELLOW)
  text(PANEL_X, 2, "H. Imabayashi", DGRAY)
  text(PANEL_X, 3, "Thinking Rabbit 1982", DGRAY)

  text(PANEL_X, 5, ("Level:  %d / %d"):format(G.level, #LEVELS), WHITE)
  text(PANEL_X, 6, LEVELS[G.level].name, LCYAN)
  text(PANEL_X, 8, ("Moves:  %d"):format(G.moves), WHITE)
  text(PANEL_X, 9, ("Pushes: %d"):format(G.pushes), WHITE)
  text(PANEL_X, 10, ("Boxes:  %d / %d"):format(placed, G.goal_count), LGREEN)
  text(PANEL_X, 11, "Best:   " .. (best and tostring(best) or "-"), YELLOW)

  text(PANEL_X, 13, "Legend:", LGRAY)
  text(PANEL_X, 14, "##", LGRAY, DGRAY)
  text(PANEL_X + 3, 14, "Wall", LGRAY)
  text(PANEL_X, 15, "[]", YELLOW, BROWN)
  text(PANEL_X + 3, 15, "Box", LGRAY)
  text(PANEL_X, 16, "[]", WHITE, GREEN)
  text(PANEL_X + 3, 16, "Box on goal", LGRAY)
  text(PANEL_X, 17, "..", LCYAN, BLACK)
  text(PANEL_X + 3, 17, "Goal", LGRAY)
  text(PANEL_X, 18, "@@", WHITE, LBLUE)
  text(PANEL_X + 3, 18, "Worker", LGRAY)

  text(PANEL_X, 20, "WASD/Arr  Move", LGRAY)
  text(PANEL_X, 21, "U Undo  R Reset", LGRAY)
  text(PANEL_X, 22, "N/P Lvl H Help", LGRAY)
  text(PANEL_X, 23, "Esc/Q   Quit", LGRAY)
end

local function draw_overlay()
  if G.state == "intro" then
    center_in_view(9,  "       S O K O B A N  (1982)       ", YELLOW, BLUE)
    center_in_view(10, "                                   ", WHITE, BLUE)
    center_in_view(11, "   Press ENTER to start playing    ", WHITE, BLUE)
    center_in_view(12, "   Press H for instructions        ", LCYAN, BLUE)
    center_in_view(13, "                                   ", WHITE, BLUE)
  elseif G.state == "help" then
    for i, line in ipairs(HELP_LINES) do
      center_in_view(5 + i, line, i == 1 and YELLOW or WHITE, BLUE)
    end
  elseif G.state == "clear" then
    center_in_view(10, "   LEVEL CLEARED!   ", BLACK, LGREEN)
    center_in_view(12, " Press ENTER for next level ", YELLOW, BLACK)
  elseif G.state == "win" then
    center_in_view(10, " ALL WAREHOUSES SOLVED! ", BLACK, YELLOW)
    center_in_view(12, " Press ENTER to play again ", WHITE, BLACK)
  end
end

function draw()
  cls(BLACK)
  fill(VIEW_X - 1, VIEW_Y - 1, VIEW_W + 2, VIEW_H + 2, DGRAY, DGRAY)
  fill(VIEW_X, VIEW_Y, VIEW_W, VIEW_H, LGRAY, BLACK)
  draw_board()
  draw_sidebar()
  draw_overlay()
end
