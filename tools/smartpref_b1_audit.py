"""Independent local APK table reader and trick-reference benchmark.
No APK, SWF or table data is distributed by this script. Not a complete SmartPref clone.
Usage: python tools/smartpref_b1_audit.py /path/to/SmartPref_1.1.73.apk
"""
import argparse, hashlib, itertools, json, math, random, struct, time, zipfile, zlib
class AMF3:
    def __init__(self, data):
        self.data, self.pos = data, 0
        self.strings, self.objects, self.traits = [], [], []
    def raw(self, n):
        x = self.data[self.pos:self.pos+n]
        if len(x) != n: raise ValueError('truncated AMF3')
        self.pos += n
        return x
    def byte(self): return self.raw(1)[0]
    def u29(self):
        x = 0
        for _ in range(3):
            b = self.byte(); x = x*128 + (b&127)
            if b<128: return x
        return x*256+self.byte()
    def string(self):
        a=self.u29()
        if not a&1: return self.strings[a>>1]
        if a==1: return ''
        s=self.raw(a>>1).decode('utf-8'); self.strings.append(s); return s
    def value(self):
        t=self.byte()
        if t in (0,1): return None
        if t in (2,3): return t==3
        if t==4:
            a=self.u29(); return a-(1<<29) if a&(1<<28) else a
        if t==5: return struct.unpack('>d',self.raw(8))[0]
        if t==6: return self.string()
        if t==9:
            a=self.u29()
            if not a&1: return self.objects[a>>1]
            out=[]
            if self.string(): raise ValueError('associative arrays unsupported')
            self.objects.append(out)
            for _ in range(a>>1): out.append(self.value())
            return out
        if t==10:
            a=self.u29()
            if not a&1: return self.objects[a>>1]
            if not a&2: dyn,fields=self.traits[a>>2]
            else:
                if a&4: raise ValueError('externalizable object unsupported')
                dyn=bool(a&8); self.string(); fields=[self.string() for _ in range(a>>4)]
                self.traits.append((dyn,fields))
            out={}; self.objects.append(out)
            for k in fields: out[k]=self.value()
            if dyn:
                while (k:=self.string()): out[k]=self.value()
            return out
        raise ValueError(f'unsupported AMF3 tag {t}')
def read_table(apk,name):
    with zipfile.ZipFile(apk) as z: raw=z.read('assets/data/'+name+'.deflate')
    d=AMF3(zlib.decompress(raw,-15)); result=d.value()
    if d.pos!=len(d.data): raise ValueError('trailing AMF3 bytes')
    return result
def rank_key(ranks): return ''.join(str(r) for r in sorted(set(ranks))) or 'N'
def bits(mask): return [r for r in range(8) if mask&(1<<r)]
def key_mask(k): return sum(1<<int(r) for r in k) if k!='N' else 0
class SuitReference:
    """Lookup behavior verified statically for <=2 exclusions; no contract policy."""
    def __init__(self, table): self.table=table
    def suit(self, own, dead, lead):
        if not 0<=own<=255 or not 0<=dead<=255 or own&dead or dead.bit_count()>2:
            raise ValueError('invalid own/excluded mask')
        return self.table[rank_key(bits(own))][rank_key(bits(dead))][int(lead)]
    def hand(self, cards, excluded=(), lead=True):
        # SmartPref rank 0=7, 7=A. Each card is (suit,rank).
        if len(set(cards))!=len(cards) or len(set(excluded))!=len(excluded) or set(cards)&set(excluded): raise ValueError('invalid own/excluded')
        if len(excluded)>2: raise ValueError('fast table path requires <=2 exclusions')
        if any(s not in range(4) or r not in range(8) for s,r in (*cards,*excluded)): raise ValueError('invalid card')
        own=[0]*4; dead=[0]*4
        for s,r in cards: own[s]|=1<<r
        for s,r in excluded: dead[s]|=1<<r
        vals=[self.suit(own[s],dead[s],lead) for s in range(4)]
        return tuple(v['take_mean'] for v in vals),tuple(v['drop_mean'] for v in vals)
    def pre_discard_ranking(self,cards):
        # Only the initial length/mean ranking in ordinary calc_final.
        take,_=self.hand(cards,lead=True)
        lens=[sum(s==i for s,r in cards) for i in range(4)]
        # Tie ordering is a Python convention, not a verified AVM2 sort guarantee.
        return sorted(range(4),key=lambda i:(-lens[i],-(take[i]+(lens[i]-2 if lens[i]>3 else 0)),i))
    def pair_scores(self,twelve):
        # Exhaustive sum-of-suit-means diagnostic, NOT SmartPref discard filtering.
        if len(twelve)!=12: raise ValueError('12 cards required')
        result=[]
        for d in itertools.combinations(twelve,2):
            h=[c for c in twelve if c not in d]; take,_=self.hand(h,d,True)
            result.append((d,sum(take)))
        return result
def audit(apk):
    table=read_table(apk,'weight_table'); hands=read_table(apk,'hands_table'); ref=SuitReference(table)
    assert len(table)==len(hands)==256
    legal=firstdiff=take_diff=drop_diff=0; max_lead=mass_error=mean_error=raw_error=0.; total=0
    for own, splits in hands.items():
        m=key_mask(own); seen=set()
        for a,b in splits:
            aa=sum(1<<r for r in a); bb=sum(1<<r for r in b)
            assert not(aa&bb or (aa|bb)&m) and (aa|bb|m)==255 and aa not in seen; seen.add(aa)
        assert len(seen)==2**(8-m.bit_count());total+=len(seen)
        assert len(table[own])==37
        for dead, pair in table[own].items():
            if m&key_mask(dead): continue
            legal+=1; assert len(pair)==2
            firstdiff+=pair[0]!=pair[1]; take_diff+=pair[0]['take_tricks']!=pair[1]['take_tricks']; drop_diff+=pair[0]['drop_tricks']!=pair[1]['drop_tricks']
            max_lead=max(max_lead,abs(pair[0]['take_mean']-pair[1]['take_mean']))
            for row in pair:
                assert row['length']==m.bit_count() and row['total']==len(seen)
                for name in ('take','drop'):
                    hist=row[name+'_tricks']; pct=row[name+'_weight']; stored=row[name+'_mean']
                    assert sum(hist)==row['total'] and all(x>=0 for x in hist)
                    mass_error=max(mass_error,abs(sum(pct)-100))
                    mean_error=max(mean_error,abs(sum(i*x/100 for i,x in enumerate(pct))-stored))
                    raw_error=max(raw_error,abs(sum(i*x/row['total'] for i,x in enumerate(hist))-stored))
    assert total==6561 and legal==3072 and mean_error<1e-10
    for lead in (False,True):
        assert ref.suit(128,0,lead)['take_mean']==1 and ref.suit(1,0,lead)['take_mean']==0
    rng=random.Random(20261205); deck=list(itertools.product(range(4),range(8)))
    holdings=[rng.sample(deck,12) for _ in range(1000)]
    t0=time.perf_counter(); checksum=sum(sum(ref.hand(h)[0]) for h in holdings); hand_s=time.perf_counter()-t0
    t0=time.perf_counter(); pairs=[ref.pair_scores(h) for h in holdings]; pair_s=time.perf_counter()-t0
    assert all(len(q)==66 for q in pairs)
    cap=[]
    for u in range(9):
        p=1/2**u; denom=math.comb(20,10)
        tv=.5*sum(math.comb(u,k)*abs(p-math.comb(20-u,10-k)/denom) for k in range(u+1))
        cap.append({'unknown':u,'tv':tv,'uniform_void':p,'capacity_void':math.comb(20-u,10)/denom})
    return {'apk_sha256':hashlib.sha256(open(apk,'rb').read()).hexdigest(),'suit_partitions':total,'legal_disjoint_lookup_pairs':legal,'variant_pairs_different':firstdiff,'take_hist_different':take_diff,'drop_hist_different':drop_diff,'max_lead_mean_difference':max_lead,'max_percent_mass_error':mass_error,'max_mean_error_vs_percentages':mean_error,'max_mean_error_vs_raw_histogram':raw_error,'host_benchmark':{'holdings':len(holdings),'reference_hand_us':1e6*hand_s/len(holdings),'all_66_discard_scores_us':1e6*pair_s/len(holdings),'checksum':checksum},'capacity_marginal':cap}
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('apk');args=p.parse_args();print(json.dumps(audit(args.apk),indent=2))
