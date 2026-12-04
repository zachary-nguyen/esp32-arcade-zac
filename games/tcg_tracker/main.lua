-- TCG point tracker: two independent 0-9 counters, one per button.
-- Top button (Left) scores the red counter on the right, drawn rotated for
-- the player across the table; bottom button (Right) scores the blue
-- counter on the left, upright for the device owner. Each press adds one
-- point and wraps 9 -> 0. A short both-button tap
-- (Rotate chord) resets both counters to zero; holding both (SoftDrop) does
-- nothing. The host's reset-to-menu, idle screensaver and deep sleep are
-- unchanged and cannot be triggered from here.
local READY,PLAYING=0,1
local left,right,state,best,pulseLeft,pulseRight

local function reset()
  left,right,state,pulseLeft,pulseRight=0,0,READY,0,0
end

local function init(_world,variant,_seed,savedBest,session)
  assert(variant==0 and (#session==0 or #session==2))
  reset(); best=savedBest
  if #session==2 then
    local a,b=string.byte(session,1,2)
    assert(a>=48 and a<=57 and b>=48 and b<=57)
    left,right=a-48,b-48
  end
end

local function input(event,_)
  if state~=PLAYING then
    -- Selection (Action) or either single button resumes the tracker;
    -- chord events are ignored until then, matching the Tetris profile.
    if event==1 or event==2 or event==3 then state=PLAYING end
    return
  end
  -- Inverted mapping: top (event 2) scores the red across counter,
  -- bottom (event 3) scores the blue owner counter.
  if event==2 then right=(right+1)%10; pulseRight=8
  elseif event==3 then left=(left+1)%10; pulseLeft=8
  elseif event==4 then left,right=0,0; pulseLeft,pulseRight=8,8
  end -- event 5 (held chord) and repeated events are deliberately ignored.
end

local function tick(_)
  -- Fixed 1/60 s step: count the press highlight down in whole frames.
  if pulseLeft>0 then pulseLeft=pulseLeft-1 end
  if pulseRight>0 then pulseRight=pulseRight-1 end
end

local function rgb(c) return (((c>>19)&31)<<11)|(((c>>10)&63)<<5)|((c>>3)&31) end
local function fill(x,y,w,h,c) arcade.fill_rect(x,y,w,h,rgb(c)) end
local function rect(x,y,w,h,c) arcade.draw_rect(x,y,w,h,rgb(c)) end
local function text(x,y,font,align,fg,bg,s) arcade.text(x,y,font,align,rgb(fg),rgb(bg),s) end

-- Scoreboard dot-matrix digits: each numeral is a 5x7 grid of 13px square
-- blocks with 2px gaps. Unlit blocks stay faintly visible, LED-matrix style.
-- Rows are 5-bit masks with the leftmost column in the high bit.
local GLYPHS={
  {14,17,17,17,17,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},
  {31,2,4,2,1,17,14},{2,6,10,18,31,2,2},{31,16,30,1,1,17,14},
  {6,8,16,30,17,17,14},{31,17,1,2,4,4,4},{14,17,17,14,17,17,14},
  {14,17,17,15,1,2,12}
}
local function reverse5(m)
  return ((m&1)<<4)|((m&2)<<2)|(m&4)|((m&8)>>2)|((m&16)>>4)
end
-- flip=true mirrors the glyph (reversed rows and reversed columns) so the
-- player across the table reads the digit upright.
local function digit(value,x0,y0,base,flip)
  local glyph=GLYPHS[value+1]
  for row=0,6 do
    local m=glyph[flip and 7-row or row+1]
    if flip then m=reverse5(m) end
    local by=y0+row*15
    for col=0,4 do
      if (m>>(4-col))&1==1 then fill(x0+col*15,by,13,13,base)
      else fill(x0+col*15,by,13,13,0x1B2A44) end
    end
  end
end

local header,white=0x19283F,0xF8F4DF
local function battery()
  local available,percent=arcade.battery()
  local fg=not available and 0xA7B1BA or (percent<=20 and 0xFF6D67 or (percent<=45 and 0xF5BE62 or 0x8EF0A0))
  rect(197,4,14,8,fg); fill(211,6,2,4,fg)
  if available then
    local n=(percent*10+50)//100
    if n>0 then fill(199,6,n,4,fg) end
  else fill(203,6,2,4,fg) end
  text(215,5,1,0,fg,header,available and (percent.."%") or "--")
end

local function render()
  -- Blue faces the owner; red is drawn rotated for the player across.
  local leftColor=pulseLeft>0 and 0xEAF6FF or 0x57CFF7
  local rightColor=pulseRight>0 and 0xFFE3E3 or 0xFF5A5A
  arcade.clear(rgb(0x101525))
  if state==READY then
    -- Ready card only: title, battery and the control hints live here.
    fill(0,0,240,18,header); fill(0,18,240,2,0x57CFF7)
    text(4,3,2,0,0xE3F3FF,header,"TCG TRACKER")
    battery()
    fill(68,26,104,84,0x17243B); rect(68,26,104,84,0x57CFF7)
    text(120,34,2,1,0xFFE085,0x17243B,"TCG TRACKER")
    text(120,58,1,1,white,0x17243B,"A: RED +1")
    text(120,71,1,1,white,0x17243B,"B: BLUE +1")
    text(120,84,1,1,white,0x17243B,"BOTH TAP: RESET 0")
    text(120,97,1,1,0x8AE4C6,0x17243B,"TAP A/B: START")
    return
  end
  -- Scoreboard only: no title, no battery, no labels, no hint bar.
  fill(119,0,2,135,0x25334A)
  digit(left,23,16,leftColor,false)
  digit(right,144,16,rightColor,true)
end

return {
  api_version=1,
  init=init,
  input=input,
  tick=tick,
  render=render,
  snapshot=function() return state,0,best end,
  take_record=function() return nil end,
  export_session=function() return string.char(left+48,right+48) end
}
