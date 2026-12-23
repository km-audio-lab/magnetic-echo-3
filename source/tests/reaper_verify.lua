-- SPDX-License-Identifier: AGPL-3.0-only
local work=assert(os.getenv("MAG_REAPER_WORK"))
assert(reaper.GetResourcePath()==work,"isolated resource directory")
local report=assert(io.open(work.."/reaper_verify.log","w"))
local function log(line) report:write(line.."\n"); report:flush() end
local function run()
    log("REAPER "..reaper.GetAppVersion())
    assert(reaper.CountTracks(0)==0)
    reaper.InsertTrackAtIndex(0,false)
    local track=assert(reaper.GetTrack(0,0))
    reaper.SetOnlyTrackSelected(track)
    reaper.SetEditCurPos(0,false,false)
    assert(reaper.InsertMedia(work.."/reference-input.wav",0)==1)
    local item=assert(reaper.GetTrackMediaItem(track,0))
    for _,attr in ipairs({"D_FADEINLEN","D_FADEOUTLEN","D_FADEINLEN_AUTO","D_FADEOUTLEN_AUTO"}) do
        reaper.SetMediaItemInfo_Value(item,attr,0)
    end
    reaper.SetMediaItemInfo_Value(item,"D_VOL",1)
    reaper.SetMediaTrackInfo_Value(track,"D_VOL",1)
    reaper.SetMediaTrackInfo_Value(reaper.GetMasterTrack(0),"D_VOL",1)
    local fx=reaper.TrackFX_AddByName(track,"VST3: Magnetic Echo 3 (KM Audio Lab)",false,-1)
    assert(fx>=0,"The native VST3 must scan")
    local _,name=reaper.TrackFX_GetFXName(track,fx)
    local _,id=reaper.TrackFX_GetNamedConfigParm(track,fx,"fx_ident")
    log(name.." | "..id)
    local params={}
    for i=0,reaper.TrackFX_GetNumParams(track,fx)-1 do
        local _,label=reaper.TrackFX_GetParamName(track,fx,i)
        if params[label]==nil then params[label]=i end
    end
    local names={"Machine","Mode","Time","Mix","Repeats","Wow & Flutter","Tape Age","Spring","Tape Crinkle","Tape Bias",
        "Low End Contour","Boost / Cut","Input Level","Output Level","Host / MIDI Sync","Clock Division","Bypass",
        "Trails","Infinite Repeats","SoS Fast Speed","SoS Overdub","SoS Splice","SoS Erase","Tap Tempo"}
    for _,label in ipairs(names) do assert(params[label]~=nil,"Missing "..label) end
    local function param(label,value)
        assert(reaper.TrackFX_SetParamNormalized(track,fx,params[label],value),"Set "..label)
        local ok,printed=reaper.TrackFX_GetFormattedParamValue(track,fx,params[label])
        assert(ok)
        log(label.." = "..printed)
    end
    for key,v in pairs({PROJECT_SRATE=48000,PROJECT_SRATE_USE=1,RENDER_SETTINGS=0,RENDER_SRATE=48000,
      RENDER_CHANNELS=2,RENDER_BOUNDSFLAG=0,RENDER_STARTPOS=0,RENDER_ENDPOS=4,RENDER_TAILFLAG=0,
      RENDER_ADDTOPROJ=0,RENDER_DITHER=0,RENDER_NORMALIZE=0}) do
        reaper.GetSetProjectInfo(0,key,v,true)
    end
    reaper.GetSetProjectInfo_String(0,"RENDER_FILE",work,true)
    reaper.GetSetProjectInfo_String(0,"RENDER_FORMAT","ZXZhdxgAAA==",true)
    reaper.GetSetProjectInfo_String(0,"RENDER_FORMAT2","",true)
    local function save(role)
        reaper.GetSetProjectInfo_String(0,"RENDER_PATTERN","magnetic-reaper-"..role,true)
        reaper.Main_SaveProjectEx(0,work.."/"..role..".rpp",0)
    end
    reaper.TrackFX_SetEnabled(track,fx,false)
    save("dry")
    reaper.TrackFX_SetEnabled(track,fx,true)
    param("Machine",0)
    param("Mode",0)
    param("Host / MIDI Sync",1)
    param("Wow & Flutter",0)
    param("Tape Crinkle",0)
    param("Tape Age",.14)
    param("Repeats",.42)
    param("Mix",.56)
    param("Trails",0)
    param("Bypass",0)
    save("fixed")
    param("Machine",.5)
    param("Mode",1)
    param("Spring",.35)
    save("multi")
    reaper.SetMediaTrackInfo_Value(track,"I_AUTOMODE",1)
    local bypass=assert(reaper.GetFXEnvelope(track,fx,params.Bypass,true))
    assert(reaper.InsertEnvelopePoint(bypass,0,0,1,0,false,true))
    assert(reaper.InsertEnvelopePoint(bypass,1.45,1,1,0,false,true))
    reaper.Envelope_SortPoints(bypass)
    save("automation")
    log("PASS real host scan, all 24 controls, saved Fixed and Multi projects and bypass envelope")
end
local ok,error=xpcall(run,debug.traceback)
if not ok then log("FAIL "..tostring(error)) end
report:close()
