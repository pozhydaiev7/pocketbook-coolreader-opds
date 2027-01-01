"""python3 -I crawl.py <folder> (suite.sh day crawl): a script for every row of every group of the settings: the row is tapped, the picture taken, the
program closed with that window open. The settings are a window over the page: ten rows a screen, a little lower
when the bar that turns the screens is not there (a group of up to ten rows)."""
import os,sys
out=sys.argv[1]; os.makedirs(out,exist_ok=True)
BAR=[357,482,611,740,869,998,1127,1256,1385,1512]; FEW=[362,497,636,775,914,1053,1192,1331,1470,1610]
# name, the screen of the settings, the row there, how many rows the group has
G=[('font',1,0,13),('format',1,1,7),('styles',1,2,14),('page',1,3,4),('display',1,4,14),('control',1,5,11),('files',1,6,12),('wifi',1,7,4),('pdf',1,8,5),('dict',1,9,5),('sync',2,1,2),('assoc',2,3,11)]
P2='tap 1060 1628\nwait 700\n'
OPEN='wait 2600\ntap 1300 900\nwait 700\ntap 702 900\nwait 600\ntap 1310 50\nwait 800\n'
for g,page,row,rows in G:
    for r in range(rows):
        if g=='font' and r==3: continue     # (the colour of the text: gray on this screen)
        s='# settings, group %s, row %d\n'%(g,r+1)+OPEN+(P2 if page==2 else '')+'tap 500 %d\nwait 700\n'%BAR[row]
        if r>=10: s+=P2
        s+='shot 0\ntap 500 %d\nwait 900\nshot 1\nquit\n#after ! grep -q "exit 139" ui.log\n'%(BAR if rows>10 else FEW)[r%10]
        s+='#after ! same 0 1\n'
        open(os.path.join(out,'c-%s-%02d.txt'%(g,r+1)),'w',newline='\n').write(s)
for r,n in ((0,'opds'),(2,'stats'),(4,'update'),(5,'cache'),(6,'debug')):
    open(os.path.join(out,'c-second-%s.txt'%n),'w',newline='\n').write('# settings, second page: %s\n'%n+OPEN+P2+'shot 0\ntap 500 %d\nwait 6000\nshot 1\nquit\n#after ! grep -q "exit 139" ui.log\n#after ! same 0 1\n'%BAR[r])
print(len(os.listdir(out)))
