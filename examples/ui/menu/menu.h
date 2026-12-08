// menu.h - a menu bar with drop-down menus, nested to any depth
//
//   menu.Create()
//   .P("File")                      // a menu on the bar
//       .M("New","file_new")        // an item: its name and command
//       .S("Recent")                // a submenu: the items up to E() go in it
//           .M("a.txt","recent").Arg(1)
//           .S("Older")             // submenus nest to any depth
//               .M("b.txt","recent").Arg(2)
//           .E()
//       .E()
//       .M("Exit","exit").C(callback)
//   ;
//
// A chosen item calls cmdHandler(cmd, arg), then its own callback (C).
// Mouse: a click on the bar opens a menu; pointing at a submenu opens it.
// Keys: Alt opens the bar; Left and Right move along the bar, or into and
// out of a submenu; Up and Down move in the open menu; Enter chooses (or
// opens a submenu); Esc closes the last menu opened.

int Strlen(char* s)
{
	int i=0;
	while(true)
	{
		if(s[i]==0)
			return i;
		i++;
	}
	return 0;
}

struct SMenuItem;
typedef int(*TMenuItemCallback)(SMenuItem& item);

// items in a menu, all menus together; nesting is limited only by this
#define MENU_MAX 256

struct SMenuItem
{
	int parent; // the menu it is in (-1: on the bar)
	char* name;
	char* cmd;
	int cmdArg;
	TMenuItemCallback cb;
	// calculated values
	int kids;   // items in its submenu (0: a plain item)
	int smW;    // submenu width
	int smH;    // submenu height (items)
	int sx;     // where its submenu opens
	int sy;
	int x;      // where it is drawn
	int y;
	int w;      // its text's width
	int row;    // rows placed so far in its submenu (layout)
};

int Max(int x, int y){return x>y?x:y;}

bool checkrect(int x, int y, int w, int h, int cx, int cy)
{
	if(cx<x)
		return false;
	if(cy<y)
		return false;
	if(cx>(x+w))
		return false;
	if(cy>(y+h))
		return false;
	return true;
}

typedef int(*TMenuCommand)(char* command, int arg);

int MenuCommand(char* command, int arg);

struct SMenu
{
	int misize;
	int curPar;
	SMenuItem mi[MENU_MAX];

	// ------------------------------------------------ building

	SMenu& Create()
	{
		misize=0;
		curPar=-1;
		return *this;
	}
	SMenu& GetIndex(int& index)
	{
		index=misize-1;
		return *this;
	}
	SMenu& Add(char* name, char* cmd, int parent)
	{
		if(misize>=MENU_MAX)
		{
			printf("menu.h: more than %i items\n", MENU_MAX);
			return *this;
		}
		mi[misize].name=name;
		mi[misize].cmd=cmd;
		mi[misize].cmdArg=0;
		mi[misize].parent=parent;
		mi[misize].cb=0;
		misize++;
		return *this;
	}
	// a menu on the bar; the items after it go in it
	SMenu& P(char *name)
	{
		Add(name,"",-1);
		curPar=misize-1;
		return *this;
	}
	// an item of the current menu
	SMenu& M(char *name, char* cmd)
	{
		if(curPar==-1)P("???");
		return Add(name,cmd,curPar);
	}
	// a submenu in the current menu; the items up to E() go in it
	SMenu& S(char *name)
	{
		if(curPar==-1)return P(name);
		Add(name,"",curPar);
		curPar=misize-1;
		return *this;
	}
	// ends the submenu S started: back to the menu it is in
	SMenu& E()
	{
		if(curPar!=-1)curPar=mi[curPar].parent;
		return *this;
	}
	SMenu& Arg(int arg)
	{
		if(misize>0)
			mi[misize-1].cmdArg=arg;
		return *this;
	}
	SMenu& C(TMenuItemCallback icb)
	{
		if(misize>0)
			mi[misize-1].cb=icb;
		return *this;
	}

	// ------------------------------------------------ state

	TMenuCommand cmdHandler;
	int mh;
	bool menuOpen;
	int menuSelected;     // the bar's open menu
	int menuHover;        // the item pointed at or chosen by the keys
	int sub[MENU_MAX];    // the submenus open below it, in order
	int subN;
	int bg;
	void Init()
	{
		mh=14;
		menuOpen=false;
		menuSelected=-1;
		menuHover=-1;
		subN=0;
		bg=0xfff0f8ff;
		cmdHandler=0;
		Create();
	}

	// the menu open at level k: 0 the bar's, then the submenus
	int Level(int k)
	{
		if(k==0)return menuSelected;
		return sub[k-1];
	}

	void CloseAll()
	{
		menuOpen=false;
		menuSelected=-1;
		menuHover=-1;
		subN=0;
	}

	// ------------------------------------------------ layout

	// sizes and places of every item and submenu, for a bar at x0, y0 of
	// width bw; a submenu opens to the right of its item, or to the left
	// when there is no room
	int MenuUpdate(int x0, int y0, int bw)
	{
		for(int i=0;i<misize;i++)
		{
			mi[i].w=Strlen(mi[i].name)*6;
			mi[i].kids=0;
			mi[i].smW=0;
			mi[i].smH=0;
			mi[i].row=0;
		}
		for(int i=0;i<misize;i++)
		{
			if(mi[i].parent!=-1)
				mi[mi[i].parent].kids++;
		}
		for(int i=0;i<misize;i++)
		{
			int p=mi[i].parent;
			if(p!=-1)
			{
				int iw=mi[i].w+10;
				if(mi[i].kids>0)iw+=14;   // room for the arrow
				mi[p].smW=Max(mi[p].smW,iw);
				mi[p].smH++;
			}
		}
		// an item comes after the menu it is in
		int bx=x0;
		for(int i=0;i<misize;i++)
		{
			int p=mi[i].parent;
			if(p==-1)
			{
				mi[i].x=bx;
				mi[i].y=y0;
				bx+=mi[i].w+10;
				mi[i].sx=mi[i].x;
				mi[i].sy=y0+mh;
				if(mi[i].sx+mi[i].smW>x0+bw)mi[i].sx=x0+bw-mi[i].smW;
			}
			else
			{
				mi[i].x=mi[p].sx;
				mi[i].y=mi[p].sy+mi[p].row*mh;
				mi[p].row++;
				mi[i].sx=mi[i].x+mi[p].smW;
				mi[i].sy=mi[i].y;
				if(mi[i].sx+mi[i].smW>x0+bw)mi[i].sx=mi[i].x-mi[i].smW;
			}
			if(mi[i].sx<x0)mi[i].sx=x0;
		}
		return 0;
	}

	// ------------------------------------------------ drawing

	// menu p's items; open: its item whose submenu is open (-1: none)
	void DrawPopup(Graph& g, int p, int open)
	{
		if(mi[p].kids==0)
			return;
		int px=mi[p].sx;
		int py=mi[p].sy;
		int pw=mi[p].smW;
		int ph=mi[p].smH*mh;
		g.fillrect(px,py,pw,ph,bg);
		g.fillrect(px,py+ph,pw,1,0x60000000);
		g.fillrect(px+pw,py,1,ph+1,0x60000000);
		for(int j=0;j<misize;j++)
		{
			if(mi[j].parent==p)
			{
				int tc=0xff000000;
				if((menuHover==j)||(open==j))
				{
					g.fillrect(px,mi[j].y,pw,mh,0xff2080ff);
					tc=0xffffffff;
				}
				stext(mi[j].name,px+5,mi[j].y+1,tc);
				if(mi[j].kids>0)
					stext(">",px+pw-10,mi[j].y+1,tc);
			}
		}
	}

	void MenuDraw(Graph& g, int x0, int y0, int w, int h)
	{
		MenuUpdate(x0,y0,w);

		g.lineH(x0,y0+mh+0,w,0x60000000);
		g.lineH(x0,y0+mh+1,w,0x40000000);
		g.lineH(x0,y0+mh+2,w,0x20000000);

		if(menuOpen&&(menuSelected!=-1))
		{
			for(int k=0;k<=subN;k++)
			{
				int open=-1;
				if(k<subN)open=sub[k];
				DrawPopup(g,Level(k),open);
			}
		}

		g.fillrect(x0,y0,w,mh,bg);

		for(int i=0;i<misize;i++)
		{
			if(mi[i].parent==-1)
			{
				int tc=0xff000000;
				if((menuHover==i)||(menuSelected==i))
				{
					g.fillrect(mi[i].x, y0, mi[i].w+10, mh,0xff2080ff);
					tc=0xffffffff;
				}
				stext(mi[i].name, mi[i].x+5, y0+1,tc);
			}
		}
	}

	// ------------------------------------------------ choosing

	void Activate(int j)
	{
		CloseAll();
		if(cmdHandler)cmdHandler(mi[j].cmd,mi[j].cmdArg);
		if(mi[j].cb)mi[j].cb(mi[j]);
	}

	// opens item j's submenu (j is in the deepest open menu) and points at
	// its first item
	void OpenSub(int j)
	{
		sub[subN]=j;
		subN++;
		menuHover=Step(j,-1,1);
	}

	// the next (dir 1) or previous (-1) item of menu p after item from (-1:
	// the first or the last); -1 when p has none
	int Step(int p, int from, int dir)
	{
		int i=from;
		for(int n=0;n<misize;n++)
		{
			if(i==-1)
			{
				if(dir>0)i=0; else i=misize-1;
			}
			else
			{
				i+=dir;
				if(i>=misize)i=0;
				if(i<0)i=misize-1;
			}
			if(mi[i].parent==p)
				return i;
		}
		return -1;
	}

	// the bar's next or previous menu, opened
	void StepBar(int dir)
	{
		int n=Step(-1,menuSelected,dir);
		if(n!=-1)menuSelected=n;
		subN=0;
		menuHover=-1;
	}

	// the item of menu p at (x, y), or -1
	int RowAt(int p, int x, int y)
	{
		if(mi[p].kids==0)
			return -1;
		for(int j=0;j<misize;j++)
		{
			if(mi[j].parent==p)
			{
				if((x>=mi[j].x)&&(x<mi[j].x+mi[p].smW)&&(y>=mi[j].y)&&(y<mi[j].y+mh))
					return j;
			}
		}
		return -1;
	}

	// keys while the bar is in use; 1 when the key was the menu's
	int MenuKey(int k)
	{
		if((k==3002)||(k==3003))
		{
			// Alt
			if(menuOpen)
				CloseAll();
			else
			{
				menuOpen=true;
				menuSelected=Step(-1,-1,1);
				menuHover=-1;
				subN=0;
			}
			return 1;
		}
		if(!menuOpen)
			return 0;
		if(menuSelected==-1)
			menuSelected=Step(-1,-1,1);
		// the menu the keys move in: the one with the item pointed at (the
		// submenus below it close), else the deepest open one
		int k0=subN;
		if((menuHover!=-1)&&(mi[menuHover].parent!=-1))
		{
			for(int k=0;k<=subN;k++)
			{
				if(Level(k)==mi[menuHover].parent)
					k0=k;
			}
		}
		if(k==1000)
		{
			// Esc: the last menu opened closes
			if(subN>0)
			{
				subN--;
				menuHover=sub[subN];
			}
			else
				CloseAll();
			return 1;
		}
		if(k==4003)
		{
			// Right: into a submenu, else the bar's next menu
			if((menuHover!=-1)&&(mi[menuHover].parent!=-1)&&(mi[menuHover].kids>0))
			{
				subN=k0;
				OpenSub(menuHover);
			}
			else
				StepBar(1);
			return 1;
		}
		if(k==4002)
		{
			// Left: out of a submenu, else the bar's previous menu
			if(k0>0)
			{
				subN=k0-1;
				menuHover=sub[subN];
			}
			else
				StepBar(-1);
			return 1;
		}
		if((k==4000)||(k==4001))
		{
			// Up, Down
			subN=k0;
			int p=Level(subN);
			int from=menuHover;
			if((from!=-1)&&(mi[from].parent!=p))from=-1;
			int dir=1;
			if(k==4000)dir=-1;
			int n=Step(p,from,dir);
			if(n!=-1)menuHover=n;
			return 1;
		}
		if((k==4013)||(k==5013))
		{
			// Enter: a submenu opens, an item is chosen
			if((menuHover!=-1)&&(mi[menuHover].parent!=-1))
			{
				if(mi[menuHover].kids>0)
				{
					subN=k0;
					OpenSub(menuHover);
				}
				else
					Activate(menuHover);
			}
			else
				CloseAll();
			return 1;
		}
		// other keys don't reach the program while a menu is open
		return 1;
	}

	int MenuHandleEvent(int x0, int y0, int w, int h, SScincEvent& ev)
	{
		MenuUpdate(x0,y0,w);

		if(ev.type=='KBDN')
			return MenuKey(ev.x);

		if(((ev.type>>24)&0xff)!='M')
			return 0;
		int mx=ev.x;
		int my=ev.y;
		bool down=((ev.type&0xffffff)=='LDN');
		bool up=((ev.type&0xffffff)=='LUP');

		if(!menuOpen)
		{
			menuSelected=-1;
			subN=0;
		}

		bool clickOnMenu=false;
		int chosen=-1;

		// the bar
		menuHover=-1;
		for(int i=0;i<misize;i++)
		{
			if(mi[i].parent==-1)
			{
				if(checkrect(mi[i].x,y0,mi[i].w+10,mh,mx,my))
				{
					menuHover=i;
					if(menuOpen&&(menuSelected!=i))
					{
						menuSelected=i;
						subN=0;
					}
					if(down)
					{
						menuOpen=!menuOpen;
						subN=0;
						if(menuOpen)
							menuSelected=i;
						else
							menuSelected=-1;
						clickOnMenu=true;
					}
				}
			}
		}

		// the open menus, the deepest first: pointing at an item closes the
		// submenus below its menu, and opens its own
		if(menuOpen&&(menuSelected!=-1)&&(menuHover==-1))
		{
			for(int k=subN;k>=0;k--)
			{
				int j=RowAt(Level(k),mx,my);
				if(j!=-1)
				{
					menuHover=j;
					subN=k;
					if(mi[j].kids>0)
					{
						sub[subN]=j;
						subN++;
						if(down||up)
							clickOnMenu=true;
					}
					else if(down||up)
					{
						chosen=j;
						clickOnMenu=true;
					}
					break;
				}
			}
		}

		if(((ev.type&0xffff)=='DN')&&(!clickOnMenu))
			CloseAll();

		if(chosen!=-1)
		{
			Activate(chosen);
			return 1;
		}

		if(clickOnMenu||(((ev.type&0xffff)=='DN')&&(my<y0+mh)))
			return 1;

		if(menuHover!=-1)
			return 1;
		return 0;
	}
};
