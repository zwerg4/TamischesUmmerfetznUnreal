import re, sys, json, os, math
import unity_yaml as u

def vec(s, key):
    m = re.search(key + r": \{x: ([-\d.eE]+), y: ([-\d.eE]+), z: ([-\d.eE]+)(?:, w: ([-\d.eE]+))?\}", s)
    if not m: return None
    return [float(x) for x in m.groups() if x is not None]

def qmul(a,b):
    ax,ay,az,aw=a; bx,by,bz,bw=b
    return [aw*bx+ax*bw+ay*bz-az*by, aw*by-ax*bz+ay*bw+az*bx, aw*bz+ax*by-ay*bx+az*bw, aw*bw-ax*bx-ay*by-az*bz]
def qrot(q,v):
    x,y,z,w=q
    # v' = q v q*
    t=[2*(y*v[2]-z*v[1]),2*(z*v[0]-x*v[2]),2*(x*v[1]-y*v[0])]
    return [v[0]+w*t[0]+(y*t[2]-z*t[1]), v[1]+w*t[1]+(z*t[0]-x*t[2]), v[2]+w*t[2]+(x*t[1]-y*t[0])]

class Scene:
    def __init__(self, path):
        self.docs = u.parse_docs(path)
        self.tr = {}   # transform fid -> dict
        self.go = {}   # go fid -> dict
        for fid,(cid,t,txt,s) in self.docs.items():
            if t in ("Transform","RectTransform"):
                go = re.search(r"m_GameObject: \{fileID: (-?\d+)", txt)
                fa = re.search(r"m_Father: \{fileID: (-?\d+)", txt)
                self.tr[fid] = dict(go=go.group(1) if go else None, father=fa.group(1) if fa else "0",
                    pos=vec(txt,"m_LocalPosition"), rot=vec(txt,"m_LocalRotation"), scale=vec(txt,"m_LocalScale"), txt=txt, rect=(t=="RectTransform"))
            if t=="GameObject":
                n = re.search(r"m_Name: (.*)", txt); a = re.search(r"m_IsActive: (\d)", txt)
                comps = re.findall(r"component: \{fileID: (-?\d+)\}", txt)
                self.go[fid] = dict(name=n.group(1).strip() if n else "?", active=a.group(1)=="1" if a else True, comps=comps)
        self.go_tr = {v["go"]:k for k,v in self.tr.items()}
    def world(self, tfid):
        t=self.tr[tfid]
        p,r,s = t["pos"] or [0,0,0], t["rot"] or [0,0,0,1], t["scale"] or [1,1,1]
        if t["father"]!="0" and t["father"] in self.tr:
            fp,fr,fs = self.world(t["father"])
            ps=[p[0]*fs[0],p[1]*fs[1],p[2]*fs[2]]
            return [a+b for a,b in zip(fp,qrot(fr,ps))], qmul(fr,r), [s[0]*fs[0],s[1]*fs[1],s[2]*fs[2]]
        return p,r,s
    def path(self, tfid):
        t=self.tr[tfid]; n=self.go.get(t["go"],{}).get("name","?")
        if t["father"]!="0" and t["father"] in self.tr: return self.path(t["father"])+"/"+n
        return n
    def active_in_hierarchy(self, tfid):
        t=self.tr[tfid]
        if not self.go.get(t["go"],{}).get("active",True): return False
        if t["father"]!="0" and t["father"] in self.tr: return self.active_in_hierarchy(t["father"])
        return True

if __name__=="__main__":
    g=u.build_guid_map()
    sc=Scene(os.path.join(u.ASSETS,"Scenes",sys.argv[1]))
    for tfid,t in sc.tr.items():
        if t["rect"]: continue
        go=sc.go.get(t["go"])
        if not go: continue
        p,r,s=sc.world(tfid)
        comps=[]
        for c in go["comps"]:
            d=sc.docs.get(c)
            if not d: continue
            info=d[1]
            if d[1]=="MonoBehaviour":
                m=re.search(r"m_Script: \{fileID: -?\d+, guid: (\w+)",d[2]); info="MB:"+os.path.basename(g.get(m.group(1),m.group(1))) if m else "MB"
            if d[1]=="BoxCollider": info+=" trig=%s size=%s c=%s"%(re.search(r"m_IsTrigger: (\d)",d[2]).group(1), vec(d[2],"m_Size"), vec(d[2],"m_Center"))
            if d[1]=="MeshFilter":
                m=re.search(r"m_Mesh: \{fileID: (-?\d+), guid: (\w+)",d[2]); info+=" "+(m.group(1)+":"+g.get(m.group(2),m.group(2)) if m else "")
            if d[1]=="MeshRenderer":
                info+=" en=%s "%re.search(r"m_Enabled: (\d)",d[2]).group(1)+str([g.get(x,x) for x in re.findall(r"guid: (\w+)",d[2])])
            if d[1]=="AudioSource":
                m=re.search(r"m_audioClip: \{fileID: -?\d+, guid: (\w+)",d[2]); info+=" "+(g.get(m.group(1),"") if m else "")+" playOnAwake=%s loop=%s vol=%s"%(re.search(r"m_PlayOnAwake: (\d)",d[2]).group(1),re.search(r"Loop: (\d)",d[2]).group(1),re.search(r"m_Volume: ([\d.]+)",d[2]).group(1))
            if d[1]=="Light":
                info+=" type=%s int=%s col=%s"%(re.search(r"m_Type: (\d)",d[2]).group(1),re.search(r"m_Intensity: ([\d.]+)",d[2]).group(1),re.search(r"m_Color: (\{.*?\})",d[2]).group(1))
            comps.append(info)
        print(sc.path(tfid), "active=%s"%sc.active_in_hierarchy(tfid), "P=%s R=%s S=%s"%([round(x,2) for x in p],[round(x,4) for x in r],[round(x,3) for x in s]), comps)
