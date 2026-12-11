-- Инварианты (свойства) игры Sokoban, которые обязаны выполняться всегда.

INV_ERR = nil
local prev = nil

local function fail(msg)
  INV_ERR = msg
  return false
end

local function snapshot()
  return {
    state = G.state,
    level = G.level,
    px = G.px,
    py = G.py,
    moves = G.moves,
    pushes = G.pushes,
  }
end

function reset_invariants()
  INV_ERR = nil
  prev = nil
end

function check_invariants()
  -- 1. Допустимое состояние автомата
  local valid = { intro = true, help = true, play = true, clear = true, win = true }
  if not valid[G.state] then
    return fail("unknown state: " .. tostring(G.state))
  end

  -- 2. Корректный номер уровня и размеры поля
  if G.level < 1 or G.level > #LEVELS then
    return fail("level out of range: " .. tostring(G.level))
  end
  if G.w <= 0 or G.h <= 0 then
    return fail("invalid board dimensions")
  end

  -- 3. Кладовщик внутри поля, не в стене и не на ящике
  if G.px < 0 or G.px >= G.w or G.py < 0 or G.py >= G.h then
    return fail(("player out of bounds: (%d,%d)"):format(G.px, G.py))
  end
  local pk = cell_key(G.px, G.py)
  if G.walls[pk] then
    return fail(("player inside wall at (%d,%d)"):format(G.px, G.py))
  end
  if G.boxes[pk] then
    return fail(("player overlaps box at (%d,%d)"):format(G.px, G.py))
  end

  -- 4. Число ящиков постоянно и равно числу целей; ящики внутри поля и не в стенах
  local bcount = 0
  for k in pairs(G.boxes) do
    bcount = bcount + 1
    local bx = k % G.w
    local by = k // G.w
    if bx < 0 or bx >= G.w or by < 0 or by >= G.h then
      return fail(("box out of bounds at (%d,%d)"):format(bx, by))
    end
    if G.walls[k] then
      return fail(("box inside wall at (%d,%d)"):format(bx, by))
    end
  end
  if bcount ~= G.box_count then
    return fail(("box count mismatch: actual %d, expected %d"):format(bcount, G.box_count))
  end
  if G.box_count ~= G.goal_count or G.goal_count <= 0 then
    return fail(("boxes (%d) != goals (%d)"):format(G.box_count, G.goal_count))
  end

  -- 5. Счётчики ходов, толчков и глубина стека отмены согласованы
  if G.moves < 0 or G.pushes < 0 then
    return fail("negative counters")
  end
  if G.pushes > G.moves then
    return fail(("pushes (%d) > moves (%d)"):format(G.pushes, G.moves))
  end
  if #G.history ~= G.moves then
    return fail(("history len (%d) != moves (%d)"):format(#G.history, G.moves))
  end

  -- 6. Число установленных ящиков не превышает число целей
  local placed = count_placed()
  if placed < 0 or placed > G.goal_count then
    return fail("invalid placed count: " .. tostring(placed))
  end

  -- 7. Состояния clear и win возможны только когда все ящики на целях
  if (G.state == "clear" or G.state == "win") and placed ~= G.goal_count then
    return fail("level marked cleared but not all boxes are on goals")
  end

  -- 8. За один ход/отмену на том же уровне игрок смещается ровно на 1 клетку
  if prev and prev.state == "play" and G.state == "play" and prev.level == G.level then
    local dm = G.moves - prev.moves
    if dm == 1 or dm == -1 then
      local dist = math.abs(G.px - prev.px) + math.abs(G.py - prev.py)
      if dist ~= 1 then
        return fail(("player jumped %d cells in one move"):format(dist))
      end
    end
  end

  prev = snapshot()
  return true
end
