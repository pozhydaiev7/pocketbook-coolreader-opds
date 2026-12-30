"""python3 -I crawl.py <folder> (suite.sh day crawl): a script for every row of every group of the settings: the row is tapped, the picture taken, the
program closed with that window open. Rows stand at 150 + 150 * n, a page holds 12."""
import os,sys
out=sys.argv[1]; os.makedirs(out,exist_ok=True)
G=[('font',1,0,10),('format',1,1,7),('styles',1,2,14),('page',1,3,4),('display',1,4,12),('control',1,5,11),('files',1,6,12),('wifi',1,7,4),('pdf',1,8,5),('dict',1,9,5),('sync',1,11,2),('assoc',2,1,11)]
P2='tap 1310 40\nwait 700\n'
OPEN='wait 2600\ntap 1300 900\nwait 700\ntap 702 900\nwait 600\ntap 1310 50\nwait 800\n'
for g,page,row,rows in G:
    for r in range(rows):
        s='# settings, group %s, row %d\n'%(g,r+1)+OPEN+(P2 if page==2 else '')+'tap 500 %d\nwait 700\n'%(150+150*row)
        if r>=12: s+='tap 1310 40\nwait 700\n'
        s+='tap 500 %d\nwait 900\nshot 1\nquit\n#after ! grep -q "exit 139" ui.log\n'%(150+150*(r%12))
        open(os.path.join(out,'c-%s-%02d.txt'%(g,r+1)),'w',newline='\n').write(s)
for r,n in enumerate(['stats','assoc','update','cache','debug']):
    open(os.path.join(out,'c-second-%s.txt'%n),'w',newline='\n').write('# settings, second page: %s\n'%n+OPEN+P2+'shot 0\ntap 500 %d\nwait 6000\nshot 1\nquit\n#after ! grep -q "exit 139" ui.log\n'%(150+150*r))
print(len(os.listdir(out)))
