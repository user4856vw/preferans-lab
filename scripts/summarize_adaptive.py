import csv, math, statistics, sys
with open(sys.argv[1]) as f: r=list(csv.DictReader(f))
assert len(r)==90
def paired(a,b,transform=lambda x:x):
    d=[transform(int(x[a]))-transform(int(x[b])) for x in r]
    m=statistics.mean(d); se=statistics.stdev(d)/math.sqrt(len(d))
    return m,se,m-1.96*se,m+1.96*se
print("N",len(r),"pool",r[0]["pool"],"open",r[0]["open"])
print("adaptive minus fixed success, SE, nominal CI",paired("adaptive_tricks","fixed_tricks",lambda x:int(x==0)))
print("adaptive minus fixed tricks, SE, nominal CI",paired("adaptive_tricks","fixed_tricks"))
for k in ["fixed_draws","adaptive_draws","fixed_ms","adaptive_ms","early","adaptive_decisions"]:
    print(k,"total",sum(float(x[k]) for x in r))
print("Pilot only; not a noninferiority certification.")
