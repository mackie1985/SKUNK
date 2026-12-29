import array,math,sys,glob,os
for f in sorted(glob.glob('out/before-*.f32')):
    a=array.array('f',open(f,'rb').read()); b=array.array('f',open(f.replace('before-','after-'),'rb').read())
    e=sum((x-y)**2 for x,y in zip(a,b)); s=sum(x*x for x in a); p=max(abs(x-y) for x,y in zip(a,b))
    print('SOUND %-30s %7.1f dB relative to the sound, peak %.1e, level %.1f dB'%(os.path.basename(f)[7:],10*math.log10((e+1e-30)/(s+1e-30)),p,10*math.log10(s/len(a)+1e-30)))
