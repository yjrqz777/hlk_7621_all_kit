#
# hua.shao@mediatek.com
#
# MTK Property Software.
#

include $(TOPDIR)/rules.mk

PKG_NAME:=hlk_daemon
PKG_RELEASE:=1

include $(INCLUDE_DIR)/package.mk

define Package/hlk_daemon
	SECTION:= HLK Custom
	CATEGORY:= HLK Custom
	TITLE:=Hlk Custom App
	DEPENDS := +libpthread
endef

define Package/hlk_daemon/description
	hlk Custom Application
endef

define Build/Prepare
	mkdir -p $(PKG_BUILD_DIR)
	cp -rfd ./src/* $(PKG_BUILD_DIR)/
endef


define Package/hlk_daemon/install
	$(INSTALL_DIR) $(1)/usr/bin
	$(INSTALL_DIR) $(1)/etc/init.d
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/hlk_daemon $(1)/usr/bin/
	$(INSTALL_BIN) ./files/hlk_daemon.init $(1)/etc/init.d/hlk_daemon
endef


$(eval $(call BuildPackage,hlk_daemon))
