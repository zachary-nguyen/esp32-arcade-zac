-- First-pick duels: four short, fair (50/50) rituals that decide which
-- player goes first in a TCG match. Any button starts or replays; ties
-- re-deal automatically. Each player reads their own side of the screen:
-- blue upright on the left, red rotated 180 degrees on the right. Every
-- result comes from the launch-seeded xorshift RNG -- no skill, timing or
-- button mashing can influence it, matching dice-roll odds exactly.
-- Worlds: high_card, coin_clash, hot_potato, holdem.
local READY,PLAYING,RESULT=0,1,2
local TITLES={"HIGH CARD","COIN CLASH","HOT POTATO","TEXAS HOLD'EM"}
local world,worldCode,phase,frames,best,winner,rng
local decided,bannerAt
local bCard,rCard,shown,face,px,pdx,fuse,holder,deal,reveal,bScore,rScore

local function random()
  local x=rng
  x=(x ~ (x<<13))&0xffffffff
  x=(x ~ (x>>17))&0xffffffff
  x=(x ~ (x<<5))&0xffffffff
  rng=x~=0 and x or 0xA4B3C2D1
  return rng
end
-- Card code = rank*4+suit, rank 2..14 (14 ace), suit 0 spade 1 heart
-- 2 diamond 3 club. Fisher-Yates over a fresh 52-card deck.
local function newDeal(count)
  local deck={}
  for rank=2,14 do for s=0,3 do deck[#deck+1]=rank*4+s end end
  for i=#deck,2,-1 do
    local j=random()%i+1
    deck[i],deck[j]=deck[j],deck[i]
  end
  local out={}
  for i=1,count do out[i]=deck[i] end
  return out
end

-- Five-card evaluator. Returns one packed score: category (0 high card ..
-- 8 straight flush) in the high nibbles, then up to five tiebreak ranks.
local function eval5(cards)
  local r={}
  for i=1,5 do r[i]=cards[i]//4 end
  for i=2,5 do
    local v=r[i]; local j=i-1
    while j>=1 and r[j]<v do r[j+1]=r[j]; j=j-1 end
    r[j+1]=v
  end
  local flush=true
  for i=2,5 do if cards[i]%4~=cards[1]%4 then flush=false end end
  local straight=(r[1]-r[2]==1) and (r[2]-r[3]==1) and (r[3]-r[4]==1) and (r[4]-r[5]==1)
  local wheel=(r[1]==14) and (r[2]==5) and (r[3]==4) and (r[4]==3) and (r[5]==2)
  local nv,nc={},{}; local n=0; local i=1
  while i<=5 do
    local j=i
    while j<5 and r[j+1]==r[i] do j=j+1 end
    n=n+1; nv[n]=r[i]; nc[n]=j-i+1; i=j+1
  end
  local cat,t1,t2,t3,t4,t5
  if straight or wheel then
    t1=wheel and 5 or r[1]; t2,t3,t4,t5=0,0,0,0
    cat=flush and 8 or 4
  else
    -- Runs are in descending RANK order, but counts can appear in any
    -- order (KK 333 runs 2,3; KK 5 33 runs 2,1,2). Classify by count,
    -- then take tiebreaks from run ranks; kickers stay rank-ordered.
    local quad,trip,p1,p2,k1,k2,k3
    for i=1,n do
      local c=nc[i]
      if c==4 then quad=nv[i]
      elseif c==3 then trip=nv[i]
      elseif c==2 then if p1 then p2=nv[i] else p1=nv[i] end
      elseif not k1 then k1=nv[i]
      elseif not k2 then k2=nv[i]
      else k3=nv[i] end
    end
    if quad then
      cat=7; t1,t2=quad,k1; t3,t4,t5=0,0,0
    elseif trip and p1 then
      cat=6; t1,t2=trip,p1; t3,t4,t5=0,0,0
    elseif flush then
      cat=5; t1,t2,t3,t4,t5=r[1],r[2],r[3],r[4],r[5]
    elseif trip then
      cat=3; t1=trip; t2,t3=k1,k2; t4,t5=0,0
    elseif p2 then
      cat=2; t1,t2,t3=p1,p2,k1; t4,t5=0,0
    elseif p1 then
      cat=1; t1=p1; t2,t3,t4=k1,k2,k3; t5=0
    else
      cat=0; t1,t2,t3,t4,t5=r[1],r[2],r[3],r[4],r[5]
    end
  end
  return (cat<<20)|(t1<<16)|(t2<<12)|(t3<<8)|(t4<<4)|t5
end
-- Best five out of seven (two hole cards plus the five board cards):
-- evaluate all 21 five-card combinations and keep the highest score.
local function best7(cards)
  local bestScore=0
  for a=1,6 do
    for b=a+1,7 do
      local five={}; local k=0
      for i=1,7 do
        if i~=a and i~=b then k=k+1; five[k]=cards[i] end
      end
      local s=eval5(five)
      if s>bestScore then bestScore=s end
    end
  end
  return bestScore
end

local function rgb(c) return (((c>>19)&31)<<11)|(((c>>10)&63)<<5)|((c>>3)&31) end
local function fill(x,y,w,h,c) arcade.fill_rect(x,y,w,h,rgb(c)) end
local function rect(x,y,w,h,c) arcade.draw_rect(x,y,w,h,rgb(c)) end
local function text(x,y,font,align,fg,bg,s) arcade.text(x,y,font,align,rgb(fg),rgb(bg),s) end

-- 5x7 pixel glyphs (leftmost column in the high bit) so red-side text can
-- mirror exactly for the player across the table, like the tracker digits.
local GLYPHS={
  ["0"]={14,17,17,17,17,17,14},["1"]={4,12,4,4,4,4,14},["2"]={14,17,1,6,8,16,31},
  ["3"]={31,2,4,2,1,17,14},["4"]={2,6,10,18,31,2,2},["5"]={31,16,30,1,1,17,14},
  ["6"]={6,8,16,30,17,17,14},["7"]={31,17,1,2,4,4,4},["8"]={14,17,17,14,17,17,14},
  ["9"]={14,17,17,15,1,2,12},["A"]={14,17,17,31,17,17,17},["J"]={3,3,3,3,19,19,12},
  ["Q"]={14,17,17,17,19,14,1},["K"]={17,18,20,24,20,18,17},
  ["W"]={17,17,17,21,21,27,17},["I"]={31,4,4,4,4,4,31},["N"]={17,25,25,21,19,19,17},
  ["H"]={17,17,17,31,17,17,17},["T"]={31,4,4,4,4,4,4}
}
local SUITS={{6,14,31,31,14},{10,31,31,14,4},{4,14,31,14,4},{10,10,31,31,4}}
local function reverse5(m)
  return ((m&1)<<4)|((m&2)<<2)|(m&4)|((m&8)>>2)|((m&16)>>4)
end
local function glyph(ch,x,y,s,color,flip)
  local g=GLYPHS[ch]
  for row=0,6 do
    local m=g[flip and 7-row or row+1]
    if flip then m=reverse5(m) end
    local by=y+row*s
    for col=0,4 do
      if (m>>(4-col))&1==1 then fill(x+col*s,by,s,s,color) end
    end
  end
end
local function suit(index,x,y,s,color,flip)
  local g=SUITS[index+1]
  for row=0,4 do
    local m=g[flip and 5-row or row+1]
    if flip then m=reverse5(m) end
    local by=y+row*s
    for col=0,4 do
      if (m>>(4-col))&1==1 then fill(x+col*s,by,s,s,color) end
    end
  end
end
local RANKS={"","","2","3","4","5","6","7","8","9","10","J","Q","K","A"}
local function rankLabel(r) return RANKS[r] end
-- A playing card face; flip=true rotates the whole card 180 degrees so the
-- red player reads it upright from across the table.
local function card(x,y,code,flip,small)
  local w,h=small and 26 or 60,small and 38 or 84
  rect(x,y,w,h,0x4E6C96); fill(x+1,y+1,w-2,h-2,0x17243B)
  local rank,su=code//4,code%4
  local label=rankLabel(rank)
  local rs=(#label==1) and (small and 3 or 6) or (small and 2 or 4)
  local rw=5*rs; local total=rw*#label+(#label-1)*rs
  local rx=x+(w-total)//2; local ry=y+(small and 2 or 6)
  local ink=(su==1 or su==2) and 0xFF8A85 or 0xF4F7FA
  if flip then
    for i=1,#label do
      local ch=string.sub(label,#label-i+1,#label-i+1)
      local gx=rx+(i-1)*(rw+rs)
      glyph(ch,x+w-(gx-x)-rw,y+h-(ry-y)-7*rs,rs,ink,true)
    end
  else
    for i=1,#label do
      glyph(string.sub(label,i,i),rx+(i-1)*(rw+rs),ry,rs,ink,false)
    end
  end
  local ss=small and 2 or 4; local sw=5*ss
  local sx=x+(w-sw)//2; local sy=y+h-sw-(small and 3 or 5)
  if flip then suit(su,x+w-(sx-x)-sw,y+h-(sy-y)-sw,ss,ink,true)
  else suit(su,sx,sy,ss,ink,false) end
end
local function back(x,y,small)
  local w,h=small and 26 or 60,small and 38 or 84
  rect(x,y,w,h,0x4E6C96); fill(x+1,y+1,w-2,h-2,0x17243B)
  fill(x+w//2-3,y+h//2-3,6,6,0x2E4468)
  fill(x+3,y+3,2,2,0x2E4468); fill(x+w-5,y+3,2,2,0x2E4468)
  fill(x+3,y+h-5,2,2,0x2E4468); fill(x+w-5,y+h-5,2,2,0x2E4468)
end

-- Winner banner: the winner's half lights in their color with a big WIN
-- glyph centered in that half and readable from the winner's seat; a
-- rematch hint sits at the bottom. Callers hold the final game moment
-- for a linger window before this appears, so players can process it.
local function banner()
  local left=winner==1
  fill(0,0,120,135,left and 0x0E2438 or 0x101525)
  fill(120,0,120,135,left and 0x101525 or 0x2A1414)
  if left then
    glyph("W",17,40,5,0xEAF6FF,false)
    glyph("I",47,40,5,0xEAF6FF,false)
    glyph("N",77,40,5,0xEAF6FF,false)
  else
    glyph("N",138,40,5,0xFFE3E3,true)
    glyph("I",168,40,5,0xFFE3E3,true)
    glyph("W",198,40,5,0xFFE3E3,true)
  end
  text(120,127,1,1,0xC7D6EA,0x101525,"WINNER GOES FIRST  -  TAP: REMATCH")
end
local function readyCard()
  fill(0,0,240,18,0x19283F); fill(0,18,240,2,0x57CFF7)
  text(4,3,2,0,0xE3F3FF,0x19283F,TITLES[worldCode])
  local available,percent=arcade.battery()
  local fg=not available and 0xA7B1BA or (percent<=20 and 0xFF6D67 or (percent<=45 and 0xF5BE62 or 0x8EF0A0))
  rect(197,4,14,8,fg); fill(211,6,2,4,fg)
  if available then
    local n=(percent*10+50)//100
    if n>0 then fill(199,6,n,4,fg) end
  else fill(203,6,2,4,fg) end
  text(215,5,1,0,fg,0x19283F,available and (percent.."%") or "--")
  fill(68,26,104,84,0x17243B); rect(68,26,104,84,0x57CFF7)
  text(120,34,2,1,0xFFE085,0x17243B,TITLES[worldCode])
  text(120,58,1,1,0xF8F4DF,0x17243B,"BLUE UPRIGHT / RED ACROSS")
  text(120,71,1,1,0xF8F4DF,0x17243B,"DEVICE ROLLS - PURE CHANCE")
  text(120,84,1,1,0xF8F4DF,0x17243B,"TIES REDEAL AUTOMATICALLY")
  text(120,97,1,1,0x8AE4C6,0x17243B,"TAP A/B: START")
end

local function renderHigh()
  if shown then
    card(30,24,bCard,false,false)
    card(150,24,rCard,true,false)
  else
    back(30,24,false); back(150,24,false)
  end
end
local function renderCoin()
  -- Each side shows the face it owns before the flip.
  glyph("H",44,26,3,0x57CFF7,false)
  glyph("T",186,26,3,0xFF5A5A,true)
  if phase==PLAYING and frames<120 then
    local tall=((frames//6)&1)==1
    arcade.circle(120,67,tall and 8 or 26,rgb(0xF5BE62),false)
    if tall then fill(118,42,4,50,0xF5BE62) else fill(96,65,48,4,0xF5BE62) end
  else
    arcade.circle(120,67,30,rgb(0xF5BE62),true)
    glyph(face==0 and "H" or "T",105,46,6,0x17243B,false)
  end
end
local function renderPotato()
  fill(0,75,240,1,0x25334A)
  if phase~=PLAYING then return end
  if frames<fuse then
    fill(px-8,60,16,14,0xC9A84C)
    fill(px-4,64,4,4,0x8A6A2C); fill(px+1,68,3,3,0x8A6A2C)
    -- Deterministic sparks from the frame count: render never rolls RNG.
    for i=1,3 do
      local sx=px+((frames*7+i*11)%19)-9
      local sy=48+((frames*13+i*7)%12)
      fill(sx,sy,2,2,(frames+i)%2==0 and 0xFFD45B or 0xFF8658)
    end
  else
    -- The blast mark stays on the losing side during the linger window.
    local bx=holder==1 and 60 or 180
    fill(bx-14,30,28,2,0xFF8658); fill(bx-14,90,28,2,0xFF8658)
    fill(bx-2,42,4,38,0xFF8658)
  end
end
local function renderHoldem()
  local showBlue=frames>=20; local showRed=frames>=50
  if showBlue then card(8,6,deal[1],false,true); card(42,6,deal[2],false,true)
  else back(8,6,true); back(42,6,true) end
  if showRed then card(176,89,deal[3],true,true); card(208,89,deal[4],true,true)
  else back(176,89,true); back(208,89,true) end
  for i=1,5 do
    local bx=49+(i-1)*29
    if i<=reveal then card(bx,50,deal[4+i],false,true) else back(bx,50,true) end
  end
end

local function render()
  arcade.clear(rgb(0x101525))
  if phase==READY then readyCard() return end
  if phase==PLAYING then
    if worldCode==1 then renderHigh()
    elseif worldCode==2 then renderCoin()
    elseif worldCode==3 then renderPotato()
    else renderHoldem() end
  else
    if worldCode==2 then
      arcade.circle(120,67,30,rgb(0xF5BE62),true)
      glyph(face==0 and "H" or "T",105,46,6,0x17243B,false)
    end
    banner()
  end
end

local function startDuel()
  phase,frames=PLAYING,0
  winner,decided,bannerAt=0,false,0
  if worldCode==1 then
    local d=newDeal(2); bCard,rCard=d[1],d[2]; shown=false
  elseif worldCode==2 then
    face=random()&1
  elseif worldCode==3 then
    -- The loser is drawn first; the potato animation merely performs it.
    holder=(random()&1)==0 and 1 or 2
    fuse=60+random()%180
    px=120; pdx=(random()&1)==0 and -3 or 3
  else
    deal=newDeal(9); reveal=0; bScore,rScore=0,0
  end
end
local function init(worldId,variant,seed,savedBest,session)
  world=worldId
  worldCode=(worldId=="high_card" and 1) or (worldId=="coin_clash" and 2) or
    (worldId=="hot_potato" and 3) or (worldId=="holdem" and 4) or 0
  assert(variant==0 and worldCode>0 and (#session==0 or #session==2 or #session==10))
  best=savedBest
  rng=seed~=0 and seed or 0xA4B3C2D1
  phase,winner,decided,bannerAt=READY,0,false,0
end
local function input(event,_)
  if event==4 or event==5 then return end -- chords never matter here
  if (event==1 or event==2 or event==3) and phase~=PLAYING then startDuel() end
end
local function tick(_)
  if phase~=PLAYING then return end
  frames=frames+1
  if worldCode==1 then
    if frames==25 then shown=true end
    if frames>=60 and not decided then
      local br,rr=bCard//4,rCard//4
      if br>rr then winner,decided,bannerAt=1,true,150 -- linger 1.5 s
      elseif rr>br then winner,decided,bannerAt=2,true,150
      elseif frames>=100 then startDuel() end -- tie: redeal
    end
  elseif worldCode==2 then
    -- Spin 2 s, then the landed coin sits readable for 1.5 s.
    if frames>=120 and not decided then
      winner,decided,bannerAt=(face==0) and 1 or 2,true,210
    end
  elseif worldCode==3 then
    if frames<fuse then
      if frames>fuse-40 then pdx=(holder==1) and -2 or 2 end
      px=px+pdx
      if px<12 then px=12; pdx=2+random()%3 end
      if px>228 then px=228; pdx=-(2+random()%3) end
    elseif not decided then
      -- Blast mark lingers 1.5 s before the banner explains it.
      winner,decided,bannerAt=(holder==1) and 2 or 1,true,fuse+90
    end
  else
    if frames==100 then reveal=3 elseif frames==160 then reveal=4
    elseif frames==220 then reveal=5 end
    if frames==280 and not decided then
      local board={deal[5],deal[6],deal[7],deal[8],deal[9]}
      local blue={deal[1],deal[2],board[1],board[2],board[3],board[4],board[5]}
      local red={deal[3],deal[4],board[1],board[2],board[3],board[4],board[5]}
      bScore,rScore=best7(blue),best7(red)
      if bScore>rScore then winner,decided,bannerAt=1,true,400 -- linger 2 s
      elseif rScore>bScore then winner,decided,bannerAt=2,true,400 end
    end
    if not decided and frames>=340 then startDuel() end -- chopped pot: redeal
  end
  if decided and frames>=bannerAt then phase=RESULT end
end
local function pack(v) return string.char(v&255,(v>>8)&255,(v>>16)&255,(v>>24)&255) end
return {
  api_version=1,
  init=init,
  input=input,
  tick=tick,
  render=render,
  snapshot=function() return phase==READY and 0 or 1,0,best end,
  take_record=function() return nil end,
  export_session=function()
    if phase~=RESULT then return "" end
    if worldCode==4 then return string.char(worldCode,winner)..pack(bScore)..pack(rScore) end
    return string.char(worldCode,winner)
  end
}
