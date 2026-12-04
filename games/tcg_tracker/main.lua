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

-- Seven-segment digit shapes: {A,B,C,D,E,F,G} lit flags for 0..9.
local SEGMENTS={
  {1,1,1,1,1,1,0},{0,1,1,0,0,0,0},{1,1,0,1,1,0,1},{1,1,1,1,0,0,1},
  {0,1,1,0,0,1,1},{1,0,1,1,0,1,1},{1,0,1,1,1,1,1},{1,1,1,0,0,0,0},
  {1,1,1,1,1,1,1},{1,1,1,1,0,1,1}
}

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

-- Draw one digit into a 56x104 cell using 10px strokes. The geometry is
-- 180-degree self-symmetric, so flip=true mirrors every segment about the
-- cell center and the player across the table reads the digit upright.
-- Unlit segments stay faintly visible for a stable scoreboard look.
local function digit(value,x0,y0,base,flip)
  local segs=SEGMENTS[value+1]
  local geometry={
    {x0+3,y0,50,10},{x0+46,y0+4,10,42},{x0+46,y0+58,10,42},{x0+3,y0+94,50,10},
    {x0,y0+58,10,42},{x0,y0+4,10,42},{x0+3,y0+47,50,10}
  }
  if flip then
    for i=1,7 do
      local g=geometry[i]
      g[1],g[2]=2*x0+56-g[1]-g[3],2*y0+104-g[2]-g[4]
    end
  end
  for i=1,7 do fill(geometry[i][1],geometry[i][2],geometry[i][3],geometry[i][4],0x1B2A44) end
  for i=1,7 do
    if segs[i]==1 then fill(geometry[i][1],geometry[i][2],geometry[i][3],geometry[i][4],base) end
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
  digit(left,32,15,leftColor,false)
  digit(right,152,15,rightColor,true)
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
